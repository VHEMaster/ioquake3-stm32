/* swGL platform adapter for the GL1 renderer. Included only by sdl_glimp.c. */
#include "Portable.h"

static SDL_Surface *swgl_frame;

static SDL_GLContext GLimp_SWGLCreateContext(SDL_Window *window)
{
	int width, height;

	SDL_GetWindowSize(window, &width, &height);
	if (!swgl_open(width, height))
	{
		SDL_SetError("swGL could not create a context");
		return NULL;
	}

	swgl_frame = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
	if (!swgl_frame)
	{
		swgl_close();
		return NULL;
	}
	SDL_SetSurfaceBlendMode(swgl_frame, SDL_BLENDMODE_NONE);
	return swgl_frame;
}

static void GLimp_SWGLDeleteContext(SDL_GLContext context)
{
	if (context)
	{
		SDL_FreeSurface(context);
		swgl_frame = NULL;
		swgl_close();
	}
}

static void GLimp_SWGLSwapWindow(SDL_Window *window)
{
	SDL_Surface *screen = SDL_GetWindowSurface(window);
	int stride, row;
	const unsigned int *pixels;

	if (!screen || !swgl_frame)
		return;

	pixels = swgl_present(&stride);
	if (!pixels || SDL_LockSurface(swgl_frame) < 0)
		return;

	for (row = 0; row < swgl_frame->h; row++)
	{
		memcpy((byte *)swgl_frame->pixels + row * swgl_frame->pitch,
		       pixels + (swgl_frame->h - row - 1) * stride,
		       (size_t)swgl_frame->w * sizeof(*pixels));
	}
	SDL_UnlockSurface(swgl_frame);

	if (SDL_BlitScaled(swgl_frame, NULL, screen, NULL) == 0)
		SDL_UpdateWindowSurface(window);
}

static int GLimp_SWGLGetAttribute(SDL_GLattr attribute, int *value)
{
	switch (attribute)
	{
	case SDL_GL_RED_SIZE:
	case SDL_GL_GREEN_SIZE:
	case SDL_GL_BLUE_SIZE:
	case SDL_GL_ALPHA_SIZE:
		*value = 8;
		break;
	case SDL_GL_DEPTH_SIZE:
		*value = 24;
		break;
	default:
		*value = 0;
		break;
	}
	return 0;
}

static int GLimp_SWGLSetAttribute(SDL_GLattr attribute, int value)
{
	(void)attribute;
	(void)value;
	return 0;
}

static SDL_bool GLimp_SWGLExtensionSupported(const char *name)
{
	const GLubyte *(APIENTRY *getString)(GLenum) = (void *)swgl_get_proc("glGetString");
	const char *extensions = getString ? (const char *)getString(GL_EXTENSIONS) : NULL;
	const size_t length = strlen(name);
	const char *p;

	if (!extensions || !length)
		return SDL_FALSE;

	for (p = strstr(extensions, name); p; p = strstr(p + length, name))
	{
		if ((p == extensions || p[-1] == ' ') && (p[length] == '\0' || p[length] == ' '))
			return SDL_TRUE;
	}
	return SDL_FALSE;
}

static int GLimp_SWGLSetSwapInterval(int interval)
{
	return interval == 0 ? 0 : SDL_SetError("swGL window surfaces do not provide swap intervals");
}

#define SDL_GL_CreateContext GLimp_SWGLCreateContext
#define SDL_GL_DeleteContext GLimp_SWGLDeleteContext
#define SDL_GL_SwapWindow GLimp_SWGLSwapWindow
#define SDL_GL_GetAttribute GLimp_SWGLGetAttribute
#define SDL_GL_SetAttribute GLimp_SWGLSetAttribute
#define SDL_GL_ResetAttributes() ((void)0)
#define SDL_GL_GetProcAddress swgl_get_proc
#define SDL_GL_ExtensionSupported GLimp_SWGLExtensionSupported
#define SDL_GL_SetSwapInterval GLimp_SWGLSetSwapInterval
