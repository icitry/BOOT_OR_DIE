#include "boot.h"

#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>

#include "console.h"
#include "loaders.h"

static void list_loaders(const struct loaders *loaders) {
    Print(L"Boot targets: %u\r\n", (UINT32)loaders->count);

    for (UINTN i = 0; i < loaders->count; ++i) {
        const struct loader *loader = &loaders->items[i];
        EFI_DEVICE_PATH_PROTOCOL *path = DevicePathFromHandle(loader->volume);
        CHAR16 *device = path ? ConvertDevicePathToText(path, FALSE, FALSE) : NULL;

        Print(L"%u: %s (%s)\r\n", (UINT32)(i + 1), loader->name, loader->file);
        if (device) {
            Print(L"   %s\r\n", device);
            FreePool(device);
        }
    }
}

static EFI_STATUS select_loader(const struct loaders *loaders, const struct loader **choice) {
    list_loaders(loaders);

    if (loaders->count == 1) {
        *choice = &loaders->items[0];
        return EFI_SUCCESS;
    }

    Print(L"Choose a boot target. Up/Down, Enter to boot, Esc to return to firmware.\r\n");
    UINTN selected = 0;

    for (;;) {
        Print(L"Selected: %u\r\n", (UINT32)(selected + 1));
        EFI_STATUS status = wait_input(NULL);
        if (EFI_ERROR(status)) {
            return status;
        }

        EFI_INPUT_KEY key;
        status = gST->ConIn->ReadKeyStroke(gST->ConIn, &key);
        if (status == EFI_NOT_READY) {
            continue;
        }

        if (EFI_ERROR(status)) {
            return status;
        }

        if (key.ScanCode == SCAN_ESC || key.UnicodeChar == 27) {
            return EFI_ABORTED;
        }

        if (key.ScanCode == SCAN_UP) {
            selected = selected ? selected - 1 : loaders->count - 1;
        }

        if (key.ScanCode == SCAN_DOWN) {
            selected = (selected + 1) % loaders->count;
        }

        if (key.UnicodeChar == L'\r') {
            *choice = &loaders->items[selected];
            return EFI_SUCCESS;
        }
    }
}

static EFI_STATUS start_loader(EFI_HANDLE parent, const struct loader *loader) {
    EFI_DEVICE_PATH_PROTOCOL *path = FileDevicePath(loader->volume, loader->file);
    if (!path) {
        return EFI_OUT_OF_RESOURCES;
    }

    EFI_HANDLE image = NULL;
    CHAR16 *exit_data = NULL;
    UINTN exit_size = 0;
    bool started = false;

    EFI_STATUS status = gBS->LoadImage(FALSE, parent, path, NULL, 0, &image);
    if (EFI_ERROR(status)) {
        Print(L"LoadImage failed: %r\r\n", status);
        goto cleanup;
    }

    if (loader->options_size) {
        VOID *interface;
        status = gBS->HandleProtocol(image, &gEfiLoadedImageProtocolGuid, &interface);
        if (EFI_ERROR(status)) {
            goto cleanup;
        }

        EFI_LOADED_IMAGE_PROTOCOL *loaded = interface;
        loaded->LoadOptions = loader->options;
        loaded->LoadOptionsSize = loader->options_size;
    }

    Print(L"Starting %s\r\n", loader->name);
    started = true;
    status = gBS->StartImage(image, &exit_size, &exit_data);
    Print(L"Boot loader returned: %r\r\n", status);

cleanup:
    if (exit_data) {
        FreePool(exit_data);
    }

    if (image) {
        EFI_STATUS unload_status = gBS->UnloadImage(image);

        // Firmware normally unloads an EFI application as soon as it returns.
        if (EFI_ERROR(unload_status) && !(started && unload_status == EFI_INVALID_PARAMETER)) {
            Print(L"UnloadImage failed: %r\r\n", unload_status);
        }
    }

    FreePool(path);
    return EFI_ERROR(status) ? status : EFI_LOAD_ERROR;
}

static EFI_STATUS launch_os(EFI_HANDLE parent) {
    struct loaders loaders = {.count = 0};
    EFI_STATUS status = find_loaders(parent, &loaders);
    if (EFI_ERROR(status)) {
        goto cleanup;
    }

    const struct loader *choice;
    status = select_loader(&loaders, &choice);
    if (EFI_ERROR(status)) {
        goto cleanup;
    }

    status = gBS->SetWatchdogTimer(0, 0, 0, NULL);
    if (!EFI_ERROR(status)) {
        status = start_loader(parent, choice);
    }

cleanup:
    free_loaders(&loaders);
    return status;
}

EFI_STATUS boot_os(EFI_HANDLE parent) {
    EFI_STATUS reset_status = gST->ConOut->Reset(gST->ConOut, FALSE);
    if (EFI_ERROR(reset_status)) {
        Print(L"Console reset failed: %r\r\n", reset_status);
    }

    EFI_STATUS status = launch_os(parent);
    if (status == EFI_ABORTED) {
        return status;
    }

    if (status == EFI_NOT_FOUND) {
        Print(L"No accessible boot loader found.\r\n");
    }

    if (EFI_ERROR(status)) {
        Print(L"BOOT_ERROR: %r\r\n", status);
        Print(L"Press Escape or Enter to return to firmware.\r\n");

        EFI_STATUS input_status = wait_dismiss();
        if (EFI_ERROR(input_status)) {
            Print(L"Input failed: %r\r\n", input_status);
        }
    }

    return status;
}
