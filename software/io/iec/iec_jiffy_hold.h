#ifndef IEC_JIFFY_HOLD_H
#define IEC_JIFFY_HOLD_H

// For software that is going to stop the C64, see IecInterface :: hold_jiffy_host(). Apart from
// iec_interface.h, whose command names clash with those of the WiFi module.
void iec_hold_jiffy_host(void);
void iec_release_jiffy_host(void);
void iec_jiffy_host_turn(void);
bool iec_is_addressing(void);

#endif
