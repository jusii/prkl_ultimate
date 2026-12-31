#include "iec_interface.h"
#include "json.h"
#include "dump_hex.h"

// How long a JiffyDOS talk waits for the host to take a byte before the pass ends.
#define JIFFY_SPIN_TICKS (configTICK_RATE_HZ / 10)

IecInterface *iec_if = NULL;

IecInterface *IecInterface :: get_iec_interface(void)
{
    if (!iec_if) {
        iec_if = new IecInterface();
    }
    return iec_if;
}

extern uint8_t  _iec_code_b_start;
extern uint32_t _iec_code_b_size;

IecInterface :: IecInterface()
{
    if(!(getFpgaCapabilities() & CAPAB_HARDWARE_IEC))
        return;

    for(int i=0;i<MAX_SLOTS;i++) {
        slaves[i] = NULL;
    }
    available_slots = 0;
    gate_loc = -1;
    in_pass = jiffy_listen = jiffy_held = jiffy_talk = talking_now = false;
    gate_value = CTRL_JIFFY_HELD;
    gate_holds = 0;
    gate_opened = gate_closed = 0;
    holds_begun = holds_seen = 0;
    rx_busy = false;

    get_patch_locations();
    program_processor();

    addressed_slave = NULL;
    atn = false;
    talking = false;
    enable = false;
    jiffy_load = false;
    jiffy_transfer = 0;
    queueToIec = xQueueCreate(2, sizeof(iec_closure_t));

    xTaskCreate( IecInterface :: start_task, "IEC Server", configMINIMAL_STACK_SIZE, this, PRIO_HW_SERVICE, &taskHandle );
}

IecInterface :: ~IecInterface()
{
    if (taskHandle) {
    	vTaskDelete(taskHandle);
    }

    HW_IEC_RESET_ENABLE = 0; // disable
}

int IecInterface :: register_slave(IecSlave *slave)
{
    for(int i=0; i < available_slots; i++) {
        if(!slaves[i]) {
            slaves[i] = slave;
            printf("Registered %s to slot %d.\n", slaves[i]->iec_identify(), i);
            return i;
        }
    }
    return -1;
}

void IecInterface :: unregister_slave(int slot)
{
    if ((slot < 0) || (slot >= MAX_SLOTS)) {
        return;
    }
    slaves[slot] = NULL;
}

void IecInterface :: program_processor(void)
{
    printf("IEC Processor found: Version = %b. Loading code...\n", HW_IEC_VERSION);
    HW_IEC_RESET_ENABLE = 0; // disable while programming
    int size = (int)&_iec_code_b_size;
    uint8_t *src = &_iec_code_b_start;
    uint8_t *dst = (uint8_t *)HW_IEC_CODE;
    for(int i=0; i<size; i++) {
        *(dst++) = *(src++);
    }
}

void IecInterface :: get_patch_locations(void)
{
    int size = (int)&_iec_code_b_size;
    uint8_t *src = &_iec_code_b_start;

    int found = 0;
    for(int i=0; i<MAX_SLOTS; i++) {
        talker_loc[i] = -1;
        listener_loc[i] = -1;
    }

    for(int i=0; i<size; i+=4) {
        // LOAD JIFFY_GATE_OPEN
        if ((src[i] == JIFFY_GATE_OPEN) && !(src[i+2] & 0xF0) && !(src[i+3] & 0x3F)) {
            gate_loc = i;
        }
    }

    for(int i=0; i<size; i+=4) {
        // Each instruction is a 32 bit word 
        uint32_t word_read = (src[i] | src[i+1]<<8 | src[i+2]<<16 | src[i+3]<<24);

        int slot_id = word_read & 7;
        // Find replacer words
        if ((word_read & 0x1F8000F8) == 0x188000F0) {
            if (slot_id < MAX_SLOTS) {
                talker_loc[slot_id] = i;
                // printf("Talker %d @ %d\n", slot_id, i / 4);
                found++;
            }
        }
        if ((word_read & 0x1F8000F8) == 0x188000F8) {
            if (slot_id < MAX_SLOTS) {
                listener_loc[slot_id] = i;
                // printf("Listener %d @ %d\n", slot_id, i / 4);
                found++;
            }
        }
        if (found >= 2*MAX_SLOTS) {
            break;
        }
    }
    available_slots = found / 2;
}

void IecInterface :: set_slot_devnum(int slot, uint8_t dev)
{
    uint8_t *dst = (uint8_t *)HW_IEC_CODE;
    dst[listener_loc[slot]] = dev | 0x20;
    dst[talker_loc[slot]] = dev | 0x40;
}

void IecInterface :: configure(void)
{
    HW_IEC_RESET_ENABLE = 0;
    enable = false;
    jiffy_listen = jiffy_held = jiffy_talk = talking_now = normal_host = false;
    for(int i=0; i < MAX_SLOTS; i++) {
        uint8_t addr = 0x1f;
        if (slaves[i]) {
            if (slaves[i]->is_enabled()) {
                addr = slaves[i]->get_address();
                enable = true;
            }
        }
        set_slot_devnum(i, addr);
    }
    if(enable) {
        HW_IEC_RESET_ENABLE = 1;
    }
}

// A JiffyDOS host sends the bits of a byte at fixed times, about 95 us from the moment the drive
// is ready. A C64 that is stopped in that time sends them late and the drive reads a wrong byte or
// a wrong end. Between two bytes it waits for the drive without a limit. So the drive's
// processor is told to keep the host waiting there, and says when it does.
// In the other direction the drive sends the bits of a byte at fixed times. When its fifo runs
// empty it ends the block, and the host waits for the next one without a limit. So there the
// task stops filling the fifo, see task().
//
// While a JiffyDOS transfer runs, everything the processor has told must have been handled. Without
// one, the fifo may hold the start of a transfer when the gate closes. So it must have been empty
// once since then, which the task tells with 'holds_seen'. A host that sent its last bytes without
// JiffyDOS does not start such a transfer. It is not waited for longer than two ticks, because a
// normal SAVE or a printer keeps the fifo filled while the task writes to a disk.
bool IecInterface :: host_can_be_stopped(uint16_t hold, uint32_t closed)
{
    vTaskSuspendAll();
    bool ok;
    if (jiffy_listen || jiffy_talk) {
        ok = (HW_IEC_RX_FIFO_STATUS & IEC_FIFO_EMPTY) && !in_pass && (!jiffy_listen || jiffy_held) &&
            (!jiffy_talk || (HW_IEC_TX_FIFO_STATUS & IEC_FIFO_EMPTY));
    } else {
        ok = ((HW_IEC_RX_FIFO_STATUS & IEC_FIFO_EMPTY) && !rx_busy) || (int16_t(holds_seen - hold) >= 0) ||
            (normal_host && ((uint32_t)xTaskGetTickCount() - closed >= 2));
    }
    xTaskResumeAll();
    return ok;
}

// The host that does not send is not waited for longer than this, in ticks (200 ms).
#define JIFFY_HOLD_TICKS 40
// A host that is sending gets at least this long between two holds, in ticks (20 ms), or reads
// that follow each other at once would leave it a few bytes each time.
#define JIFFY_RUN_TICKS 4
// How long one hold lasts before a host that waits gets its turn, in ticks (20 ms).
#define JIFFY_TURN_TICKS 4

void IecInterface :: hold_jiffy_host(void)
{
    if (!iec_if || (iec_if->gate_loc < 0)) {
        return;
    }
    for (int i = 0; iec_if->jiffy_host_runs() && (i < JIFFY_HOLD_TICKS) &&
            (iec_if->gate_holds || ((uint32_t)xTaskGetTickCount() - iec_if->gate_opened < JIFFY_RUN_TICKS)); i++) {
        vTaskDelay(1);
    }
    vTaskSuspendAll();
    if (!iec_if->gate_holds++) {
        // Another value each time, so that a late answer to the hold before this one is not
        // taken for the answer to this one.
        iec_if->gate_value = CTRL_JIFFY_HELD | ((iec_if->gate_value + 1) & 0x0F);
        iec_if->jiffy_held = false;
        HW_IEC_RAM(iec_if->gate_loc) = iec_if->gate_value;
    }
    uint16_t hold = ++iec_if->holds_begun;
    uint32_t closed = xTaskGetTickCount();
    xTaskResumeAll();
    // The fifo is empty before its last byte and the end of the block are out: two ticks more.
    int more = 2;
    for (int i = 0; iec_if->enable && (i < JIFFY_HOLD_TICKS); i++) {
        if (!iec_if->host_can_be_stopped(hold, closed)) {
            more = 2;
        } else if (!iec_if->jiffy_talk || !more--) {
            break;
        }
        vTaskDelay(1);
    }
    iec_if->gate_closed = xTaskGetTickCount(); // the turns count from here
}

void IecInterface :: release_jiffy_host(void)
{
    if (!iec_if || (iec_if->gate_loc < 0)) {
        return;
    }
    vTaskSuspendAll();
    if (iec_if->gate_holds && !--iec_if->gate_holds) {
        HW_IEC_RAM(iec_if->gate_loc) = JIFFY_GATE_OPEN;
        iec_if->jiffy_held = false;
        iec_if->gate_opened = xTaskGetTickCount();
    }
    xTaskResumeAll();
    if (iec_if->jiffy_talk && iec_if->talking_now) {
        iec_closure_t wake = { NULL, NULL, NULL }; // the task fills the fifo again at once
        xQueueSend(iec_if->queueToIec, &wake, 0);
    }
}

void IecInterface :: jiffy_host_turn(void)
{
    // Only for a host that stands at the gate: one that is silent has nothing to send.
    if (iec_if && (iec_if->jiffy_held || (iec_if->jiffy_talk && iec_if->talking_now)) &&
            ((uint32_t)xTaskGetTickCount() - iec_if->gate_closed >= JIFFY_TURN_TICKS)) {
        release_jiffy_host();
        hold_jiffy_host();
    }
}

bool IecInterface :: is_addressing(void)
{
    return iec_if && iec_if->enable &&
            (iec_if->atn || ((HW_IEC_RX_FIFO_STATUS & (IEC_FIFO_EMPTY | IEC_FIFO_CTRL)) == IEC_FIFO_CTRL));
}

void iec_hold_jiffy_host(void)    { IecInterface :: hold_jiffy_host(); }
void iec_release_jiffy_host(void) { IecInterface :: release_jiffy_host(); }
void iec_jiffy_host_turn(void)    { IecInterface :: jiffy_host_turn(); }
bool iec_is_addressing(void)      { return IecInterface :: is_addressing(); }

// Writes one slave's device number into the processor, for a number that changes
// while the drive is in use (U0>). Unlike configure(), the processor is not held
// in reset, because the command that asks for this is still on the bus.
void IecInterface :: readdress(int slot)
{
    if ((slot < 0) || (slot >= MAX_SLOTS) || !slaves[slot] || !slaves[slot]->is_enabled()) {
        return;
    }
    set_slot_devnum(slot, slaves[slot]->get_address());
}

void IecInterface :: reset(void)
{
    HW_IEC_RESET_ENABLE = 0;
    for(int i=0; i < MAX_SLOTS; i++) {
        if (slaves[i]) {
            slaves[i]->reset();
        }
    }
    configure();
}

void IecInterface :: start_task(void *a)
{
	IecInterface *iec = (IecInterface *)a;
	iec->task();
}

// this is actually the task
void IecInterface :: task()
{
    uint8_t data;
    iec_closure_t closure;
    BaseType_t gotSomething;

    while(1) {

        gotSomething = xQueueReceive(queueToIec, &closure, 2); // here is the vTaskDelay(2) that used to be here

        // A closure runs before the slaves are locked, because it can run for long, as a warp
        // copy does, and must not keep other tasks from a drive meanwhile.
        if (gotSomething == pdTRUE) {
            if (closure.func) {
                closure.func(closure.obj, closure.data);
            }
        }

        // The slaves are locked for one pass over the bus, so the drive's own entry points,
        // which lock again for every byte, only count up and down (CR-6). The pass unlocks
        // exactly the slaves it locked.
        IecSlave *locked[MAX_SLOTS];
        for (int i = 0; i < MAX_SLOTS; i++) {
            locked[i] = slaves[i];
            if (locked[i]) {
                locked[i]->lock();
            }
        }

        in_pass = true;
        uint8_t a;
        for (int loopcnt = 0; loopcnt < 500; loopcnt++) {
            uint16_t begun = holds_begun; // read first: a hold that begins after the look at the fifo does not count
            a = HW_IEC_RX_FIFO_STATUS;
            if (a & IEC_FIFO_EMPTY) {
                holds_seen = begun;
                break;
            }

            rx_busy = true;
            data = HW_IEC_RX_DATA;

            if(a & IEC_FIFO_CTRL) {
                switch(data) {
                    case CTRL_READY_FOR_TX:
                    case CTRL_JIFFYLOAD:
                        DBGIEC(".RTS.");
                        jiffy_load = (data == CTRL_JIFFYLOAD);
                        jiffy_talk = jiffy_talk || jiffy_load;
                        normal_host = normal_host && !jiffy_load;
                        if (addressed_slave) {
                            addressed_slave->talk();
                            HW_IEC_TX_FIFO_RELEASE = 1;
                            talking = true;
                        } else {
                            HW_IEC_TX_CTRL = IEC_CMD_TX_TERM;
                        }
                        break;

                    case CTRL_EOI:
                        DBGIEC(".EOI]\n");
                        if (addressed_slave) {
                            addressed_slave->push_ctrl(SLAVE_CMD_EOI);
                        }
                        addressed_slave = NULL;
                        jiffy_listen = jiffy_held = false;
                        break;

                    case CTRL_JIFFY_LISTEN:
                        jiffy_listen = true;
                        normal_host = false;
                        break;

                    case CTRL_JIFFY_TALK:
                        jiffy_talk = true;
                        normal_host = false;
                        break;

                    case CTRL_ATN_BEGIN:
                        DBGIEC("\n[ATN.");
                        jiffy_listen = jiffy_held = jiffy_talk = false;
                        atn = true;
                        talking = false;
                        break;

                    case CTRL_ATN_END:
                        DBGIEC(".ATN>");
                        atn = false;
                        start_fast_transfer();
                        break;

                    case CTRL_BYTE_TXED:
                        DBGIEC("o");
                        if (addressed_slave) {
                            addressed_slave->pop_data();
                        }
                        break;

                    case CTRL_DEV1:
                        DBGIEC(".Slave0.");
                        addressed_slave = slaves[0];
                        if (addressed_slave) {
                            addressed_slave->push_ctrl(SLAVE_CMD_ATN);
                        }
                        break;
                    
                    case CTRL_DEV2:
                        DBGIEC(".Slave1.");
                        addressed_slave = slaves[1];
                        if (addressed_slave) {
                            addressed_slave->push_ctrl(SLAVE_CMD_ATN);
                        }
                        break;

                    case CTRL_DEV3:
                        DBGIEC(".Slave2.");
                        addressed_slave = slaves[2];
                        if (addressed_slave) {
                            addressed_slave->push_ctrl(SLAVE_CMD_ATN);
                        }
                        break;

                    default:
                        if (gate_holds && (data == gate_value)) {
                            jiffy_held = true;
                        }
                        DBGIECV(".<%b>.", data);
                        break;
                }
            } else {
                if(atn) {
                    DBGIECV(".<%b>.", data);

                    if(data >= 0x60) {  // workaround for passing of wrong atn codes talk/untalk
                        if (addressed_slave) {
                            DBGIECV(".CMD(%b).", data);
                            addressed_slave->push_ctrl(data);
                        }
                    }
                } else {
                    DBGIECV(".%b.", data);
                    normal_host = !jiffy_listen;
                    if (addressed_slave) {
                        addressed_slave->push_data(data);
                    }
                }
            }
            rx_busy = false;
        }

        t_channel_retval st;

        jiffy_transfer = 0;
        if(talking) {
            while(1) {
                if (jiffy_talk && gate_holds) {
                    break; // somebody is going to stop the C64: let the fifo run empty
                }
                if (jiffy_load) {
                    // Spin while the fifo is full, which does not last while the host takes
                    // the bytes. A host that stops taking them must not hold this task, and
                    // the slaves' locks, for ever: the pass then ends, as for a normal talk.
                    TickType_t spin_start = xTaskGetTickCount();
                    while ((HW_IEC_TX_FIFO_STATUS & IEC_FIFO_FULL) &&
                           ((xTaskGetTickCount() - spin_start) < JIFFY_SPIN_TICKS))
                        ;
                    if (HW_IEC_TX_FIFO_STATUS & IEC_FIFO_FULL)
                        break;
                } else {
                    // Exit loop when fifo is full
                    if(HW_IEC_TX_FIFO_STATUS & IEC_FIFO_FULL)
                        break;
                }

                if (addressed_slave) {
                    st = addressed_slave->prefetch_data(data);
                } else {
                    st = IEC_READ_ERROR;
                }

                if(st == IEC_OK) {
                    HW_IEC_TX_DATA = data;
                    jiffy_transfer++;
#if IECDEBUG > 2
                    outbyte(data < 0x20?'.':data);
#endif
                } else if(st == IEC_LAST) {
                    HW_IEC_TX_LAST = data;
                    jiffy_transfer++;
#if IECDEBUG > 2
                    outbyte(data < 0x20?'.':data);
                    DBGIEC("[LAST]");
#endif
                    talking = false;
                    break;
                } else if(st == IEC_BUFFER_END) {
                    DBGIEC("[BEND]");
                    break;
                } else {
                    printf("Talk Error = %d\n", st);
                    HW_IEC_TX_CTRL = IEC_CMD_TX_TERM;
                    talking = false;
                    break;
                }
            }
#if IECDEBUG > 2
            outbyte('\'');
#endif
        }
        if (jiffy_load) {
            if (addressed_slave) {
                addressed_slave->pop_more(jiffy_transfer);
            } else {
                jiffy_load = false;
            }
        }

        talking_now = talking;
        in_pass = false;

        for (int i = MAX_SLOTS - 1; i >= 0; i--) {
            if (locked[i]) {
                locked[i]->unlock();
            }
        }
    }
}

// At the end of an ATN sequence: a transfer a slave asked for starts now, IDEDOS's speeder
// after the UNLISTEN that follows its M-E (doc/softiec_ide64_mode.md). That ATN sequence
// addressed nobody, so the processor is back in its idle loop and takes the command; one
// that addressed a slave is a host that did not do what IDEDOS does, and the request is
// dropped. The channel is selected as a TALK or LISTEN to it would select it, which for a
// read also rewinds it to the last byte the host acknowledged: IDEDOS read the load address
// over the standard protocol and ended that talk with ATN.
void IecInterface :: start_fast_transfer(void)
{
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (!slaves[i]) {
            continue;
        }
        int channel = 0;
        int kind = slaves[i]->take_fast_transfer(channel);
        if ((kind == IEC_FAST_NONE) || addressed_slave) {
            continue;
        }
        if (kind == IEC_FAST_REFUSE) { // no channel takes part: the host gets no acknowledge
            HW_IEC_TX_FIFO_RELEASE = 1; // ATN held the fifo flushed
            HW_IEC_TX_CTRL = IEC_CMD_FAST_REFUSE;
            DBGIECV(".FAST REFUSE.");
            continue;
        }
        addressed_slave = slaves[i];
        addressed_slave->push_ctrl(SLAVE_CMD_ATN);
        addressed_slave->push_ctrl(0x60 | (channel & 15));
        talking = false;
        jiffy_load = false;
        HW_IEC_TX_FIFO_RELEASE = 1; // ATN held the fifo flushed
        HW_IEC_TX_CTRL = (kind == IEC_FAST_LOAD) ? IEC_CMD_FAST_LOAD : IEC_CMD_FAST_SAVE;
        DBGIECV(".FAST(%d,%d).", kind, channel);
    }
}

void IecInterface :: run_from_iec(iec_closure_t *c)
{
    xQueueSend(queueToIec, c, 2000);
}


void IecInterface :: info(StreamTextLog &b)
{
    if (!iec_if) {
        return;
    }

    char buffer[64];
    b.format("SoftwareIEC:  %s\n", iec_if->enable ? "Enabled" : "Disabled");
    for(int i=0;i<MAX_SLOTS;i++) {
        if (iec_if->slaves[i]) {
            if (iec_if->slaves[i]->is_enabled()) {
                b.format("  %s (Bus ID: %d)\n", iec_if->slaves[i]->iec_identify(), iec_if->slaves[i]->get_address());
            } else {
                b.format("  %s (Disabled)\n", iec_if->slaves[i]->iec_identify());
            }
            iec_if->slaves[i]->info(b);
        }
    }
    b.format("\n");
}

void IecInterface :: info(JSON_List *lst)
{
    if (!iec_if) {
        return;
    }

    for(int i=0;i<MAX_SLOTS;i++) {
        if (iec_if->slaves[i]) {
            JSON_Object *new_obj = JSON::Obj();
            new_obj->add("bus_id", iec_if->slaves[i]->get_address());
            new_obj->add("enabled", iec_if->slaves[i]->is_enabled());
            iec_if->slaves[i]->info(new_obj);
            lst->add(JSON::Obj()->add(iec_if->slaves[i]->iec_identify(), new_obj));
        }
    }
}

void IecInterface :: info(Message& msg, int& offs)
{
    if (!iec_if) {
        return;
    }

    for(int i=0;i<MAX_SLOTS;i++) {
        if (iec_if->slaves[i]) {
            msg.message[offs++] = iec_if->slaves[i]->get_type();
            msg.message[offs++] = iec_if->slaves[i]->get_address();
            msg.message[offs++] = iec_if->slaves[i]->is_enabled() ? 1 : 0;
            msg.message[0] ++;
            msg.length += 3;
        }            
    }
}

void IecInterface :: master_open_file(int device, int channel, const char *filename, bool write)
{
    printf("Open '%s' on device '%d', channel %d\n", filename, device, channel);
	HW_IEC_TX_FIFO_RELEASE = 1;
    HW_IEC_TX_CTRL = IEC_CMD_GO_MASTER;
    HW_IEC_TX_DATA = 0x20 | (((uint8_t)device) & 0x1F); // listen!
    HW_IEC_TX_DATA = 0xF0 | (((uint8_t)channel) & 0x0F); // open on channel x
    HW_IEC_TX_CTRL = IEC_CMD_ATN_TO_TX;

    int len = strlen(filename);
    for (int i=0;i<len;i++) {
        while(HW_IEC_TX_FIFO_STATUS & IEC_FIFO_FULL)
            vTaskDelay(2);
        if (i == (len-1)) {
            HW_IEC_TX_LAST = (uint8_t)filename[i]; // EOI
        } else {
        	HW_IEC_TX_DATA = (uint8_t)filename[i];
        }
    }
    if(!write) {
        while(!(HW_IEC_TX_FIFO_STATUS & IEC_FIFO_EMPTY))
            vTaskDelay(2);
        HW_IEC_TX_CTRL = IEC_CMD_GO_MASTER;
        HW_IEC_TX_DATA = 0x3F; // unlisten
        HW_IEC_TX_CTRL = IEC_CMD_ATN_RELEASE;
        // and talk!
        HW_IEC_TX_CTRL = IEC_CMD_GO_MASTER;
        HW_IEC_TX_DATA = 0x40 | (((uint8_t)device) & 0x1F); // talk
        HW_IEC_TX_DATA = 0x60 | (((uint8_t)channel) & 0x0F); // open channel
        HW_IEC_TX_CTRL = IEC_CMD_ATN_TO_RX;
    }
}        

void flush_rx(void)
{
    uint8_t a;
    do {
        a = HW_IEC_RX_FIFO_STATUS;
        if (a & IEC_FIFO_EMPTY) {
            break;
        }
        uint8_t data = HW_IEC_RX_DATA;
        if (a & IEC_FIFO_CTRL) {
            DBGIECV("<%02x>", data);
        } else {
            DBGIECV("[%02x]", data);
        }
    }
    while(1);
}

bool IecInterface :: master_send_cmd(int device, uint8_t *cmd, int length)
{
    //printf("Send command on device '%d' [%s]\n", device, cmd);
    flush_rx();
#if IECDEBUG > 1
    dump_hex_relative(cmd, length);
#endif
	HW_IEC_TX_FIFO_RELEASE = 1;
    HW_IEC_TX_CTRL = IEC_CMD_GO_MASTER;
    HW_IEC_TX_DATA = 0x20 | (((uint8_t)device) & 0x1F); // listen!
    HW_IEC_TX_DATA = 0x6F;
    HW_IEC_TX_CTRL = IEC_CMD_ATN_TO_TX;

    int timeout = 0;
    for (int i=0;i<length;i++) {
        while(HW_IEC_TX_FIFO_STATUS & IEC_FIFO_FULL) {
            timeout++;
            if (timeout > 50) {
                printf("Timeout on TX FIFO\n");
                return false;
            }
            vTaskDelay(2);
        }
        if (i == (length-1)) {
            HW_IEC_TX_LAST = cmd[i];
        } else {
            HW_IEC_TX_DATA = cmd[i];
        }
    }
    timeout = 0;
    while(!(HW_IEC_TX_FIFO_STATUS & IEC_FIFO_EMPTY)) {
        timeout++;
        if (timeout > 50) {
            printf("Timeout on TX FIFO\n");
            return false;
        }
        vTaskDelay(2);
    }

    HW_IEC_TX_CTRL = IEC_CMD_GO_MASTER;
    HW_IEC_TX_DATA = 0x3F; // unlisten
    HW_IEC_TX_CTRL = IEC_CMD_ATN_RELEASE;

    timeout = 0;
    while(!(HW_IEC_TX_FIFO_STATUS & IEC_FIFO_EMPTY)) {
        timeout++;
        if (timeout > 50) {
            printf("Timeout on TX FIFO\n");
            return false;
        }
        vTaskDelay(2);
    }
    flush_rx();
    return true;
}

void IecInterface :: master_read_status(int device)
{
    printf("Reading status channel from device %d\n", device);
	HW_IEC_TX_FIFO_RELEASE = 1;
    HW_IEC_TX_CTRL = IEC_CMD_GO_MASTER;
    HW_IEC_TX_DATA = 0x40 | (((uint8_t)device) & 0x1F); // listen!
    HW_IEC_TX_DATA = 0x6F; // channel 15
    HW_IEC_TX_CTRL = IEC_CMD_ATN_TO_RX;
}

bool IecInterface :: run_drive_code(int device, uint16_t addr, uint8_t *code, int length)
{
    printf("Load drive code. Length = %d\n", length);
    uint8_t buffer[40];
    uint16_t address = addr;
    int size;
    strcpy((char*)buffer, "M-W");
    while(length > 0) {
        size = (length > 32)?32:length;
        buffer[3] = (uint8_t)(address & 0xFF);
        buffer[4] = (uint8_t)(address >> 8);
        buffer[5] = (uint8_t)(size);
        for(int i=0;i<size;i++) {
            buffer[6+i] = *(code++);
        }
        printf(".");
        if(!master_send_cmd(device, buffer, size+6))
            return false;
        length -= size;
        address += size;
    }
    strcpy((char*)buffer, "M-E");
    buffer[3] = (uint8_t)(addr & 0xFF);
    buffer[4] = (uint8_t)(addr >> 8);
    printf("\n");
    return master_send_cmd(device, buffer, 5);
}
