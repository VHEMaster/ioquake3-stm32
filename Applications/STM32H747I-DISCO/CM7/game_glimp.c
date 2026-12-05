#include "renderergl1/tr_local.h"
#include "Portable.h"
#include "swgl_display.h"

void (APIENTRYP qglActiveTextureARB)(GLenum);
void (APIENTRYP qglClientActiveTextureARB)(GLenum);
void (APIENTRYP qglMultiTexCoord2fARB)(GLenum, GLfloat, GLfloat);
void (APIENTRYP qglLockArraysEXT)(GLint, GLsizei);
void (APIENTRYP qglUnlockArraysEXT)(void);

#define GLE(ret, name, ...) ret (APIENTRYP qgl##name)(__VA_ARGS__);
QGL_1_1_PROCS
QGL_1_1_FIXED_FUNCTION_PROCS
QGL_DESKTOP_1_1_PROCS
QGL_DESKTOP_1_1_FIXED_FUNCTION_PROCS
QGL_3_0_PROCS
#undef GLE

int qglMajorVersion = 1, qglMinorVersion = 1;
int qglesMajorVersion, qglesMinorVersion;

void GLimp_Init(qboolean fixedFunction)
{
    (void)fixedFunction;
    if (!swgl_open(BOARD_SWGL_WIDTH, BOARD_SWGL_HEIGHT)) {
        ri.Error(ERR_FATAL, "swGL: could not create the framebuffer");
    }

#define GLE(ret, name, ...) qgl##name = (ret (APIENTRYP)(__VA_ARGS__))swgl_get_proc("gl" #name);
    QGL_1_1_PROCS
    QGL_1_1_FIXED_FUNCTION_PROCS
    QGL_DESKTOP_1_1_PROCS
    QGL_DESKTOP_1_1_FIXED_FUNCTION_PROCS
#undef GLE

    glConfig.vidWidth = BOARD_SWGL_WIDTH;
    glConfig.vidHeight = BOARD_SWGL_HEIGHT;
    glConfig.windowAspect = (float)glConfig.vidWidth / glConfig.vidHeight;
    glConfig.colorBits = 32;
    glConfig.depthBits = 24;
    glConfig.stencilBits = 0;
    glConfig.deviceSupportsGamma = qfalse;
    glConfig.isFullscreen = qtrue;
    glConfig.numTextureUnits = 1;
    glConfig.textureEnvAddAvailable = qfalse;
    glConfig.textureCompression = TC_NONE;
    Q_strncpyz(glConfig.vendor_string, "swGL", sizeof(glConfig.vendor_string));
    Q_strncpyz(glConfig.renderer_string, "swGL (Cortex-M7)", sizeof(glConfig.renderer_string));
    Q_strncpyz(glConfig.version_string, "1.1", sizeof(glConfig.version_string));
}

void GLimp_Shutdown(void) { swgl_close(); }
void GLimp_EndFrame(void) { board_swgl_present(); }
void GLimp_Minimize(void) {}
void GLimp_LogComment(char *comment) { (void)comment; }

void GLimp_SetGamma(unsigned char red[256], unsigned char green[256], unsigned char blue[256])
{
    (void)red;
    (void)green;
    (void)blue;
}
