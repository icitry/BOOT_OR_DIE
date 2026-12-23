#ifndef BOD_DISPLAY_H
#define BOD_DISPLAY_H

#include <Uefi.h>

#include <Protocol/GraphicsOutput.h>

struct canvas;

struct display {
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *pixels;
    UINT32 width, height, original_mode;
};

// Pass a zero-initialized display and close it after every open attempt.
EFI_STATUS open_display(struct display *display, const struct canvas *canvas);
EFI_STATUS present(const struct display *display, const struct canvas *canvas);
EFI_STATUS present_native(const struct display *display, const struct canvas *canvas);
EFI_STATUS close_display(struct display *display);

#endif
