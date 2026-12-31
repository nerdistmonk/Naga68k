/*
 *  video.h - the Mac's window
 */

#ifndef VIDEO_H
#define VIDEO_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	float scale;		/* starting window size, 1 to 4 */
	bool fullscreen;
	bool integer_scaling;	/* whole multiples only, with black borders */
	bool nearest;		/* sharp pixels instead of smoothing */
	bool vsync;
	const char *renderer;	/* SDL renderer name */
} video_options;

bool Video_Open(const char *title, int width, int height,
	const video_options *options);
void Video_Close(void);

/*
 *  Redraws part of the picture. screen holds the whole Mac screen with
 *  (1 << depth) bits per pixel (depth 0 to 3), indexing into palette,
 *  whose entries are 0xAARRGGBB.
 */
void Video_Draw(const uint8_t *screen, int depth, const uint32_t *palette,
	int top, int left, int bottom, int right);
void Video_Present(void);

void Video_SetFullscreen(bool on);
/* captures the mouse, which then reports movement rather than position */
void Video_SetCaptured(bool on);
void Video_SetSpeedName(const char *name);	/* shown in the title */
void Video_Screenshot(void);
/* asks whether to quit although the Mac is still running */
bool Video_ConfirmQuit(void);
void Video_Raise(void);
SDL_Window *Video_Window(void);		/* for message boxes; may be NULL */

/* rewrites a mouse event's window position to Mac screen pixels */
void Video_ConvertEvent(SDL_Event *event);
void Video_GetMouse(float *x, float *y);	/* in Mac screen pixels */

#ifdef __cplusplus
}
#endif

#endif
