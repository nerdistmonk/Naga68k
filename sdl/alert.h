/*
 *  alert.h - error messages in a window of their own
 */

#ifndef ALERT_H
#define ALERT_H

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* waits for the button; parent may be NULL */
void Alert_Show(SDL_Window *parent, const char *title, const char *text,
	const char *button);

#ifdef __cplusplus
}
#endif

#endif
