#include <stdint.h>
extern volatile uint8_t hw_rx[4], hw_voice[32], hw_glyph[512], hw_vic_split;
#define BLING_RX_DATA  hw_rx[0]
#define BLING_RX_GET   hw_rx[1]
#define BLING_RX_FLAGS hw_rx[2]
#define BLING_RX_IRQEN hw_rx[3]
#define C64_VOICE_ADSR(x) hw_voice[x]
#define C64_GLYPH_DATA   hw_glyph
#define C64_GLYPH_XPOS   hw_glyph[504]
#define C64_GLYPH_YPOS   hw_glyph[506]
#define C64_GLYPH_XSIZE  hw_glyph[508]
#define C64_GLYPH_YSIZE  hw_glyph[509]
#define C64_GLYPH_ENABLE hw_glyph[511]
#define C64_VIC_SPLIT    hw_vic_split
