#include "display.h"

#include "../engine/canvas.h"
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>

struct viewport {
    UINT32 x, y;
    UINT32 width, height;
    UINT32 scale;
};

static UINT32 preferred_mode(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop) {
    UINT32 selected = gop->Mode->Mode;
    if (gop->Mode->Info->HorizontalResolution <= 1024) {
        return selected;
    }

    for (UINT32 mode = 0; mode < gop->Mode->MaxMode; ++mode) {
        EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info = NULL;
        UINTN size;
        if (!EFI_ERROR(gop->QueryMode(gop, mode, &size, &info)) && info) {
            if (info->HorizontalResolution == 800 && info->VerticalResolution == 600) {
                selected = mode;
            }

            FreePool(info);
        }
    }

    return selected;
}

static EFI_STATUS allocate_display(struct display *display, const struct canvas *canvas) {
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE *mode = display->gop->Mode;
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info = mode->Info;
    UINT32 width = info->HorizontalResolution, height = info->VerticalResolution;
    if (canvas->width <= 0 || canvas->height <= 0 || width < (UINT32)canvas->width ||
        height < (UINT32)canvas->height || width > 4096 || height > 2160 ||
        width > MAX_UINTN / height / sizeof(*display->pixels)) {
        return EFI_UNSUPPORTED;
    }

    display->width = width;
    display->height = height;
    display->pixels = AllocateZeroPool((UINTN)width * height * sizeof(*display->pixels));
    if (!display->pixels) {
        return EFI_OUT_OF_RESOURCES;
    }

    EFI_GRAPHICS_OUTPUT_BLT_PIXEL black = {.Red = 0, .Green = 0, .Blue = 0, .Reserved = 0};
    return display->gop->Blt(display->gop, &black, EfiBltVideoFill, 0, 0, 0, 0, width, height, 0);
}

EFI_STATUS open_display(struct display *display, const struct canvas *canvas) {
    VOID *interface;
    EFI_STATUS status = gBS->LocateProtocol(&gEfiGraphicsOutputProtocolGuid, NULL, &interface);
    if (EFI_ERROR(status)) {
        return status;
    }

    display->gop = interface;
    display->original_mode = display->gop->Mode->Mode;
    UINT32 selected = preferred_mode(display->gop);
    if (selected != display->original_mode) {
        status = display->gop->SetMode(display->gop, selected);
        if (EFI_ERROR(status)) {
            return status;
        }
    }

    return allocate_display(display, canvas);
}

EFI_STATUS close_display(struct display *display) {
    if (display->pixels) {
        FreePool(display->pixels);
        display->pixels = NULL;
    }

    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = display->gop;
    display->gop = NULL;
    if (gop && gop->Mode->Mode != display->original_mode) {
        return gop->SetMode(gop, display->original_mode);
    }

    return EFI_SUCCESS;
}

static struct viewport fit_canvas(const struct display *display, const struct canvas *canvas) {
    UINT32 scale_x = display->width / (UINT32)canvas->width;
    UINT32 scale_y = display->height / (UINT32)canvas->height;
    UINT32 scale = scale_x < scale_y ? scale_x : scale_y;
    UINT32 width = (UINT32)canvas->width * scale, height = (UINT32)canvas->height * scale;

    return (struct viewport){
        .x = (display->width - width) / 2,
        .y = (display->height - height) / 2,
        .width = width,
        .height = height,
        .scale = scale,
    };
}

static void copy_canvas(const struct display *display, const struct canvas *canvas,
                        struct viewport view) {
    for (UINT32 y = 0; y < view.height; ++y) {
        EFI_GRAPHICS_OUTPUT_BLT_PIXEL *row =
            &display->pixels[(UINTN)(view.y + y) * display->width + view.x];
        const uint32_t *source = &canvas->pixels[y / view.scale * (UINT32)canvas->width];

        for (UINT32 x = 0; x < view.width; ++x) {
            uint32_t color = source[x / view.scale];

            // The canvas stores packed RGB, while GOP takes separate byte fields.
            row[x] = (EFI_GRAPHICS_OUTPUT_BLT_PIXEL){
                .Blue = (UINT8)color,
                .Green = (UINT8)(color >> 8),
                .Red = (UINT8)(color >> 16),
            };
        }
    }
}

static EFI_STATUS present_view(const struct display *display, const struct canvas *canvas,
                               struct viewport view) {
    copy_canvas(display, canvas, view);
    return display->gop->Blt(display->gop, display->pixels, EfiBltBufferToVideo, view.x, view.y,
                             view.x, view.y, view.width, view.height,
                             display->width * sizeof(*display->pixels));
}

EFI_STATUS present(const struct display *display, const struct canvas *canvas) {
    struct viewport view = fit_canvas(display, canvas);
    if (!view.scale) {
        return EFI_UNSUPPORTED;
    }

    return present_view(display, canvas, view);
}

EFI_STATUS present_native(const struct display *display, const struct canvas *canvas) {
    UINT32 width = (UINT32)canvas->width;
    UINT32 height = (UINT32)canvas->height;
    if (!width || !height || width > display->width || height > display->height) {
        return EFI_UNSUPPORTED;
    }

    struct viewport view = {
        .x = (display->width - width) / 2,
        .y = (display->height - height) / 2,
        .width = width,
        .height = height,
        .scale = 1,
    };
    return present_view(display, canvas, view);
}
