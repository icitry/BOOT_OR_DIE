#include "loaders.h"

#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/SimpleFileSystem.h>

struct fallback {
    const CHAR16 *name;
    const CHAR16 *file;
    const CHAR16 *alternate;
};

static const struct fallback fallbacks[] = {
    {.name = L"Windows Boot Manager", .file = L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi"},
    {.name = L"systemd-boot", .file = L"\\EFI\\systemd\\systemd-bootx64.efi"},
    {
        .name = L"Ubuntu",
        .file = L"\\EFI\\ubuntu\\shimx64.efi",
        .alternate = L"\\EFI\\ubuntu\\grubx64.efi",
    },
    {
        .name = L"Debian",
        .file = L"\\EFI\\debian\\shimx64.efi",
        .alternate = L"\\EFI\\debian\\grubx64.efi",
    },
    {
        .name = L"Fedora",
        .file = L"\\EFI\\fedora\\shimx64.efi",
        .alternate = L"\\EFI\\fedora\\grubx64.efi",
    },
};

static CHAR16 lower_case(CHAR16 letter) {
    return letter >= L'A' && letter <= L'Z' ? (CHAR16)(letter - L'A' + L'a') : letter;
}

static bool same_path(const CHAR16 *a, const CHAR16 *b) {
    while (*a && lower_case(*a) == lower_case(*b)) {
        ++a;
        ++b;
    }

    return *a == *b;
}

static bool is_game(const struct filesystems *files, const struct loader *loader) {
    if (loader->volume != files->game->DeviceHandle) {
        return false;
    }

    const CHAR16 *game_file = file_name(files->game->FilePath);
    return !game_file || same_path(game_file, loader->file);
}

static bool already_listed(const struct loaders *loaders, const struct loader *loader) {
    for (UINTN i = 0; i < loaders->count; ++i) {
        const struct loader *item = &loaders->items[i];
        if (item->volume != loader->volume || !same_path(item->file, loader->file) ||
            item->options_size != loader->options_size) {
            continue;
        }

        if (!item->options_size ||
            CompareMem(item->options, loader->options, item->options_size) == 0) {
            return true;
        }
    }

    return false;
}

static EFI_STATUS check_file(const struct loader *loader) {
    VOID *interface;
    EFI_STATUS status = gBS->HandleProtocol(loader->volume, &gEfiSimpleFileSystemProtocolGuid,
                                            &interface);
    if (EFI_ERROR(status)) {
        return status;
    }

    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *files = interface;
    EFI_FILE_PROTOCOL *root;
    status = files->OpenVolume(files, &root);
    if (EFI_ERROR(status)) {
        return status;
    }

    EFI_FILE_PROTOCOL *file;
    status = root->Open(root, &file, (CHAR16 *)loader->file, EFI_FILE_MODE_READ, 0);
    if (!EFI_ERROR(status)) {
        status = file->Close(file);
    }

    EFI_STATUS closed = root->Close(root);
    return EFI_ERROR(status) ? status : closed;
}

EFI_STATUS add_loader(const struct filesystems *files, struct loaders *loaders,
                      const struct loader *loader) {
    if (is_game(files, loader) || already_listed(loaders, loader)) {
        return EFI_NOT_FOUND;
    }

    EFI_STATUS status = check_file(loader);
    if (EFI_ERROR(status)) {
        return status;
    }

    if (loaders->count == MAX_LOADERS) {
        return EFI_OUT_OF_RESOURCES;
    }

    loaders->items[loaders->count++] = *loader;
    return EFI_SUCCESS;
}

static bool has_entry(const struct loaders *loaders, EFI_HANDLE volume) {
    for (UINTN i = 0; i < loaders->count; ++i) {
        if (loaders->items[i].volume == volume) {
            return true;
        }
    }

    return false;
}

static EFI_STATUS find_fallbacks(const struct filesystems *files, struct loaders *loaders) {
    for (UINTN i = 0; i < files->count; ++i) {
        EFI_HANDLE volume = files->volumes[i];
        if (has_entry(loaders, volume)) {
            continue;
        }

        for (UINTN j = 0; j < sizeof(fallbacks) / sizeof(*fallbacks); ++j) {
            struct loader loader = {
                .volume = volume,
                .name = fallbacks[j].name,
                .file = fallbacks[j].file,
            };

            EFI_STATUS status = add_loader(files, loaders, &loader);
            if (status == EFI_NOT_FOUND && fallbacks[j].alternate) {
                loader.file = fallbacks[j].alternate;
                status = add_loader(files, loaders, &loader);
            }

            if (status == EFI_OUT_OF_RESOURCES) {
                return status;
            }
        }
    }

    return loaders->count ? EFI_SUCCESS : EFI_NOT_FOUND;
}

EFI_STATUS find_loaders(EFI_HANDLE parent, struct loaders *loaders) {
    VOID *image;
    EFI_STATUS status = gBS->HandleProtocol(parent, &gEfiLoadedImageProtocolGuid, &image);
    if (EFI_ERROR(status)) {
        return status;
    }

    struct filesystems files = {.game = image};
    status = gBS->LocateHandleBuffer(ByProtocol, &gEfiSimpleFileSystemProtocolGuid, NULL,
                                     &files.count, &files.volumes);
    if (EFI_ERROR(status)) {
        return status;
    }

    status = read_entries(&files, loaders);
    if (!EFI_ERROR(status) || status == EFI_NOT_FOUND) {
        status = find_fallbacks(&files, loaders);
    }

    FreePool(files.volumes);
    return status;
}

void free_loaders(struct loaders *loaders) {
    for (UINTN i = 0; i < loaders->count; ++i) {
        if (loaders->items[i].record) {
            FreePool(loaders->items[i].record);
        }
    }

    loaders->count = 0;
}
