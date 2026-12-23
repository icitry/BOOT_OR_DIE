#include "boot.h"

#include <stdbool.h>

#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Protocol/SimpleFileSystem.h>

#include "console.h"

enum { MAX_LOADERS = 16 };

struct loaders {
    EFI_HANDLE volumes[MAX_LOADERS];
    UINTN count;
};

// EFI_FILE_PROTOCOL.Open takes a mutable path parameter.
static CHAR16 windows_loader[] = L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi";

static EFI_STATUS check_loader(EFI_HANDLE volume) {
    VOID *interface;
    EFI_STATUS status = gBS->HandleProtocol(volume, &gEfiSimpleFileSystemProtocolGuid, &interface);
    if (EFI_ERROR(status)) {
        return status;
    }

    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *files = interface;
    EFI_FILE_PROTOCOL *root;
    status = files->OpenVolume(files, &root);
    if (EFI_ERROR(status)) {
        return status;
    }

    EFI_FILE_PROTOCOL *loader;
    EFI_STATUS close_status;
    status = root->Open(root, &loader, windows_loader, EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(status)) {
        goto cleanup;
    }

    status = loader->Close(loader);

cleanup:
    close_status = root->Close(root);
    return EFI_ERROR(status) ? status : close_status;
}

static EFI_STATUS find_loaders(struct loaders *loaders) {
    EFI_HANDLE *volumes;
    UINTN count;
    loaders->count = 0;

    EFI_STATUS status = gBS->LocateHandleBuffer(ByProtocol, &gEfiSimpleFileSystemProtocolGuid, NULL,
                                                &count, &volumes);
    if (EFI_ERROR(status)) {
        return status;
    }

    // The buffer is owned here. Its firmware handles stay valid after it is freed.
    for (UINTN i = 0; i < count; ++i) {
        if (EFI_ERROR(check_loader(volumes[i]))) {
            continue;
        }

        if (loaders->count == MAX_LOADERS) {
            status = EFI_OUT_OF_RESOURCES;
            break;
        }

        loaders->volumes[loaders->count++] = volumes[i];
    }

    FreePool(volumes);

    if (EFI_ERROR(status)) {
        return status;
    }

    if (loaders->count == 0) {
        Print(L"No Windows Boot Manager found on accessible filesystems.\r\n");
        return EFI_NOT_FOUND;
    }

    return EFI_SUCCESS;
}

static void list_loaders(const struct loaders *loaders) {
    Print(L"Windows loader candidates: %u\r\n", (UINT32)loaders->count);

    for (UINTN i = 0; i < loaders->count; ++i) {
        EFI_DEVICE_PATH_PROTOCOL *path = DevicePathFromHandle(loaders->volumes[i]);
        CHAR16 *description = path ? ConvertDevicePathToText(path, FALSE, FALSE) : NULL;
        Print(L"%u: %s\r\n", (UINT32)(i + 1), description ? description : L"<unavailable>");
        if (description) {
            FreePool(description);
        }
    }
}

static EFI_STATUS select_loader(const struct loaders *loaders, EFI_HANDLE *volume) {
    list_loaders(loaders);
    if (loaders->count == 1) {
        *volume = loaders->volumes[0];
        return EFI_SUCCESS;
    }

    Print(L"Multiple Windows loaders: select explicitly. Up/Down, Enter; Esc returns to "
          L"firmware.\r\n");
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
            *volume = loaders->volumes[selected];
            return EFI_SUCCESS;
        }
    }
}

static EFI_STATUS start_loader(EFI_HANDLE parent, EFI_HANDLE volume) {
    EFI_STATUS status = check_loader(volume);
    if (EFI_ERROR(status)) {
        return status;
    }

    EFI_DEVICE_PATH_PROTOCOL *path = FileDevicePath(volume, windows_loader);
    if (!path) {
        return EFI_OUT_OF_RESOURCES;
    }

    EFI_HANDLE loader = NULL;
    CHAR16 *exit_data = NULL;
    UINTN exit_size = 0;
    bool started = false;

    status = gBS->LoadImage(FALSE, parent, path, NULL, 0, &loader);
    if (EFI_ERROR(status)) {
        Print(L"LoadImage failed: %r\r\n", status);
        goto cleanup;
    }

    Print(L"Starting EFI target: %s\r\n", windows_loader);
    started = true;

    status = gBS->StartImage(loader, &exit_size, &exit_data);
    Print(L"Windows loader returned: %r. Windows startup is not confirmed.\r\n", status);
    if (!EFI_ERROR(status)) {
        status = EFI_ABORTED;
    }

cleanup:
    if (exit_data) {
        FreePool(exit_data);
    }

    if (loader) {
        EFI_STATUS unload_status = gBS->UnloadImage(loader);

        // Firmware normally unloads an EFI application as soon as it returns.
        if (EFI_ERROR(unload_status) && !(started && unload_status == EFI_INVALID_PARAMETER)) {
            Print(L"UnloadImage failed: %r\r\n", unload_status);
        }
    }

    FreePool(path);
    return status;
}

static EFI_STATUS launch_windows(EFI_HANDLE parent) {
    struct loaders loaders = {.count = 0};
    EFI_STATUS status = find_loaders(&loaders);
    if (EFI_ERROR(status)) {
        return status;
    }

    EFI_HANDLE volume;
    status = select_loader(&loaders, &volume);
    if (EFI_ERROR(status)) {
        return status;
    }

    status = gBS->SetWatchdogTimer(0, 0, 0, NULL);
    return EFI_ERROR(status) ? status : start_loader(parent, volume);
}

EFI_STATUS boot_windows(EFI_HANDLE parent) {
    EFI_STATUS reset_status = gST->ConOut->Reset(gST->ConOut, FALSE);
    if (EFI_ERROR(reset_status)) {
        Print(L"Console reset failed: %r\r\n", reset_status);
    }

    EFI_STATUS status = launch_windows(parent);
    if (EFI_ERROR(status)) {
        Print(L"BOOT_ERROR: %r\r\n", status);
        Print(L"Press Escape or Enter to return to firmware. Select the original Windows Boot "
              L"Manager.\r\n");
        EFI_STATUS input_status = wait_dismiss();
        if (EFI_ERROR(input_status)) {
            Print(L"Input failed: %r\r\n", input_status);
        }
    }

    return status;
}
