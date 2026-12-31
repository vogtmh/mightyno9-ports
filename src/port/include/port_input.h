#ifndef MN9_PORT_INPUT_H
#define MN9_PORT_INPUT_H
#include "input_bindings.h"
#include "touch_controls.h"
void port_input_raw(InputRaw *raw);
void port_input_screen(uint64_t screen, float version_width, int menu);
const TouchPad *port_input_touch(void);
/* Consume one frame of pointer events: began highlights on down; pressed
	activates on release. down remains physical; origin_* identifies the down
	endpoint for menu hit testing. Drags, multitouch and cancellation never tap. */
InputPointer port_input_pointer(void);
const char *port_input_key_name(int code);
void port_input_swap(int swap);
/* Game thread only. Amplitudes are 0..65535; zero duration or two zero amplitudes stop rumble. */
void port_rumble_play(unsigned low, unsigned high, unsigned duration_ms);
void port_rumble_stop(void);
void port_performance_mode(int mode);
/* Writes the next presented frame to path as a 24-bit BMP. */
void port_request_screenshot(const char *path);
#endif
