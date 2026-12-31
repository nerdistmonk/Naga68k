/*
 *  video.c - the Mac's window
 *
 *  The picture is kept at the Mac's resolution in a texture, and SDL scales
 *  it to whatever size the window is. Follows basilisk68k's video code.
 */

#include "video.h"

#include <stdio.h>
#include <stdlib.h>

static SDL_Window *window = NULL;
static SDL_Renderer *renderer = NULL;
static SDL_Texture *texture = NULL;
static uint32_t *pixels = NULL;
static int mac_width;
static int mac_height;

bool Video_Open(const char *title, int width, int height,
	const video_options *options)
{
	SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE
		| SDL_WINDOW_HIGH_PIXEL_DENSITY;

	mac_width = width;
	mac_height = height;

	if (options->fullscreen) {
		flags |= SDL_WINDOW_FULLSCREEN;
	}

	/* the renderer hint must be set first: it decides the window's kind */
	SDL_SetHint(SDL_HINT_RENDER_DRIVER, options->renderer);

	window = SDL_CreateWindow(title, (int)((float)width * options->scale),
		(int)((float)height * options->scale), flags);
	if (NULL == window) {
		fprintf(stderr, "SDL_CreateWindow fails: %s\n", SDL_GetError());
		return false;
	}
	/* not possible on Wayland, so failure does not matter */
	SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED,
		SDL_WINDOWPOS_CENTERED);

	renderer = SDL_CreateRenderer(window, NULL);
	if (NULL == renderer) {
		fprintf(stderr,
			"Cannot start the %s renderer (%s), trying the others\n",
			options->renderer, SDL_GetError());
		SDL_ResetHint(SDL_HINT_RENDER_DRIVER);
		renderer = SDL_CreateRenderer(window, NULL);
	}
	if (NULL == renderer) {
		fprintf(stderr, "SDL_CreateRenderer fails: %s\n", SDL_GetError());
		return false;
	}
	if (options->vsync) {
		SDL_SetRenderVSync(renderer, 1);
	}

	if (! SDL_SetRenderLogicalPresentation(renderer, width, height,
		options->integer_scaling
			? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE
			: SDL_LOGICAL_PRESENTATION_LETTERBOX))
	{
		fprintf(stderr, "SDL_SetRenderLogicalPresentation fails: %s\n",
			SDL_GetError());
		return false;
	}

	texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
		SDL_TEXTUREACCESS_STREAMING, width, height);
	pixels = calloc((size_t)width * (size_t)height, sizeof *pixels);
	if ((NULL == texture) || (NULL == pixels)) {
		fprintf(stderr, "Cannot create the screen: %s\n", SDL_GetError());
		return false;
	}
	if (options->nearest) {
		SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
	}

	Video_Present();
	return true;
}

void Video_Close(void)
{
	if (NULL != texture) {
		SDL_DestroyTexture(texture);
		texture = NULL;
	}
	if (NULL != renderer) {
		SDL_DestroyRenderer(renderer);
		renderer = NULL;
	}
	if (NULL != window) {
		SDL_DestroyWindow(window);
		window = NULL;
	}
	free(pixels);
	pixels = NULL;
}

void Video_Draw(const uint8_t *screen, int depth, const uint32_t *palette,
	int top, int left, int bottom, int right)
{
	int bits = 1 << depth;
	int per_byte = 8 / bits;
	int mask = (1 << bits) - 1;
	int row_bytes = mac_width / per_byte;
	int x;
	int y;
	SDL_Rect changed;

	if (NULL == texture) {
		return;
	}

	for (y = top; y < bottom; ++y) {
		const uint8_t *src = screen + (size_t)y * (size_t)row_bytes;
		uint32_t *dst = pixels + (size_t)y * (size_t)mac_width;

		for (x = left; x < right; ++x) {
			/* the leftmost pixel is in the high bits */
			int shift = (per_byte - 1 - (x % per_byte)) * bits;

			dst[x] = palette[(src[x / per_byte] >> shift) & mask];
		}
	}

	changed.x = left;
	changed.y = top;
	changed.w = right - left;
	changed.h = bottom - top;
	SDL_UpdateTexture(texture, &changed,
		pixels + (size_t)top * (size_t)mac_width + left,
		mac_width * (int)sizeof *pixels);

	Video_Present();
}

void Video_Present(void)
{
	if (NULL == texture) {
		return;
	}
	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
	SDL_RenderClear(renderer);
	SDL_RenderTexture(renderer, texture, NULL, NULL);
	SDL_RenderPresent(renderer);
}

void Video_SetFullscreen(bool on)
{
	SDL_SetWindowFullscreen(window, on);
}

void Video_Grab(bool on)
{
	SDL_SetWindowRelativeMouseMode(window, on);
	SDL_SetWindowMouseGrab(window, on);
}

SDL_Window *Video_Window(void)
{
	return window;
}

void Video_Raise(void)
{
	SDL_RaiseWindow(window);
}

void Video_ConvertEvent(SDL_Event *event)
{
	SDL_ConvertEventToRenderCoordinates(renderer, event);
}

void Video_GetMouse(float *x, float *y)
{
	float window_x;
	float window_y;

	SDL_GetMouseState(&window_x, &window_y);
	if (! SDL_RenderCoordinatesFromWindow(renderer, window_x, window_y, x, y)) {
		*x = window_x;
		*y = window_y;
	}
}
