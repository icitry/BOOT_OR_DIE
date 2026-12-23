#include "loaders.h"

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

static bool is_partition(const EFI_DEVICE_PATH_PROTOCOL *node) {
    return DevicePathType(node) == MEDIA_DEVICE_PATH &&
           DevicePathSubType(node) == MEDIA_HARDDRIVE_DP &&
           DevicePathNodeLength(node) == sizeof(HARDDRIVE_DEVICE_PATH);
}

static bool same_partition(const HARDDRIVE_DEVICE_PATH *a, const HARDDRIVE_DEVICE_PATH *b) {
    if (a->PartitionNumber != b->PartitionNumber || a->SignatureType != b->SignatureType ||
        a->MBRType != b->MBRType) {
        return false;
    }

    if (a->SignatureType == SIGNATURE_TYPE_GUID) {
        return CompareMem(a->Signature, b->Signature, sizeof(a->Signature)) == 0;
    }

    return a->SignatureType == SIGNATURE_TYPE_MBR &&
           CompareMem(a->Signature, b->Signature, sizeof(UINT32)) == 0;
}

static EFI_HANDLE partition_volume(const struct filesystems *files,
                                   const HARDDRIVE_DEVICE_PATH *partition) {
    EFI_HANDLE match = NULL;

    for (UINTN i = 0; i < files->count; ++i) {
        EFI_DEVICE_PATH_PROTOCOL *node = DevicePathFromHandle(files->volumes[i]);
        if (!node) {
            continue;
        }

        for (; !IsDevicePathEnd(node); node = NextDevicePathNode(node)) {
            if (!is_partition(node) || !same_partition(partition, (HARDDRIVE_DEVICE_PATH *)node)) {
                continue;
            }

            if (match) {
                return NULL;
            }

            match = files->volumes[i];
            break;
        }
    }

    return match;
}

const CHAR16 *file_name(const EFI_DEVICE_PATH_PROTOCOL *node) {
    if (!node || DevicePathType(node) != MEDIA_DEVICE_PATH ||
        DevicePathSubType(node) != MEDIA_FILEPATH_DP) {
        return NULL;
    }

    UINTN length = DevicePathNodeLength(node);
    if (length <= SIZE_OF_FILEPATH_DEVICE_PATH || length % sizeof(CHAR16) != 0) {
        return NULL;
    }

    const CHAR16 *name = ((const FILEPATH_DEVICE_PATH *)node)->PathName;
    UINTN capacity = (length - SIZE_OF_FILEPATH_DEVICE_PATH) / sizeof(*name);
    if (name[0] != L'\\' || StrnLenS(name, capacity) != capacity - 1) {
        return NULL;
    }

    return name;
}

static bool resolve_path(const struct filesystems *files, EFI_DEVICE_PATH_PROTOCOL *path,
                         struct loader *loader) {
    EFI_DEVICE_PATH_PROTOCOL *file = path;

    if (is_partition(path)) {
        loader->volume = partition_volume(files, (HARDDRIVE_DEVICE_PATH *)path);
        file = NextDevicePathNode(path);
    } else {
        EFI_STATUS status = gBS->LocateDevicePath(&gEfiSimpleFileSystemProtocolGuid, &file,
                                                  &loader->volume);
        if (EFI_ERROR(status)) {
            return false;
        }
    }

    loader->file = file_name(file);
    return loader->volume && loader->file && IsDevicePathEnd(NextDevicePathNode(file));
}

static bool parse_entry(const struct filesystems *files, struct loader *loader, UINTN size) {
    const EFI_LOAD_OPTION *entry = loader->record;
    if (size < sizeof(*entry) || !(entry->Attributes & LOAD_OPTION_ACTIVE) ||
        (entry->Attributes & LOAD_OPTION_HIDDEN) ||
        (entry->Attributes & LOAD_OPTION_CATEGORY) != LOAD_OPTION_CATEGORY_BOOT) {
        return false;
    }

    // The packed description ends at the first UTF-16 terminator before the device path.
    UINT8 *data = loader->record;
    UINTN available = size - sizeof(*entry);
    UINTN path_size = entry->FilePathListLength;
    if (path_size < END_DEVICE_PATH_LENGTH || path_size > available ||
        available - path_size < sizeof(CHAR16)) {
        return false;
    }

    loader->name = (const CHAR16 *)(data + sizeof(*entry));
    UINTN capacity = (available - path_size) / sizeof(CHAR16);
    UINTN length = StrnLenS(loader->name, capacity);
    if (length >= capacity) {
        return false;
    }

    UINTN offset = sizeof(*entry) + (length + 1) * sizeof(CHAR16);
    EFI_DEVICE_PATH_PROTOCOL *path = (EFI_DEVICE_PATH_PROTOCOL *)(data + offset);
    if (!IsDevicePathValid(path, path_size) || !resolve_path(files, path, loader)) {
        return false;
    }

    UINTN options_size = size - offset - path_size;
    if (options_size > MAX_UINT32) {
        return false;
    }

    loader->options_size = (UINT32)options_size;
    loader->options = options_size ? data + offset + path_size : NULL;
    return true;
}

static EFI_STATUS read_entry(const struct filesystems *files, struct loaders *loaders, UINT16 id) {
    CHAR16 variable[9];
    UnicodeSPrint(variable, sizeof(variable), L"Boot%04x", (UINT32)id);

    struct loader loader = {0};
    UINTN size;
    EFI_STATUS status = GetEfiGlobalVariable2(variable, &loader.record, &size);
    if (EFI_ERROR(status)) {
        return status;
    }

    status = EFI_NOT_FOUND;
    if (parse_entry(files, &loader, size)) {
        status = add_loader(files, loaders, &loader);
    }

    if (EFI_ERROR(status)) {
        FreePool(loader.record);
    }

    return status;
}

EFI_STATUS read_entries(const struct filesystems *files, struct loaders *loaders) {
    UINT16 current = 0;
    UINTN current_size = sizeof(current);
    EFI_STATUS status = gRT->GetVariable(L"BootCurrent", &gEfiGlobalVariableGuid, NULL,
                                         &current_size, &current);
    bool has_current = !EFI_ERROR(status) && current_size == sizeof(current);

    VOID *buffer;
    UINTN size;
    status = GetEfiGlobalVariable2(L"BootOrder", &buffer, &size);
    if (EFI_ERROR(status)) {
        return status;
    }

    const UINT16 *order = buffer;
    for (UINTN i = 0; i < size / sizeof(*order); ++i) {
        if (has_current && order[i] == current) {
            continue;
        }

        status = read_entry(files, loaders, order[i]);
        if (status == EFI_OUT_OF_RESOURCES) {
            break;
        }
    }

    FreePool(buffer);
    return status == EFI_OUT_OF_RESOURCES ? status : EFI_SUCCESS;
}
