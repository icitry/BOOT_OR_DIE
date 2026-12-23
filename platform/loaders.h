#ifndef BOD_LOADERS_H
#define BOD_LOADERS_H

#include <stdbool.h>

#include <Uefi.h>
#include <Protocol/LoadedImage.h>

enum { MAX_LOADERS = 16 };

struct loader {
    EFI_HANDLE volume;
    const CHAR16 *name;
    const CHAR16 *file;
    VOID *options;
    UINT32 options_size;
    // Registered entries own the buffer backing the name, path and startup options.
    VOID *record;
};

struct loaders {
    struct loader items[MAX_LOADERS];
    UINTN count;
};

struct filesystems {
    EFI_HANDLE *volumes;
    UINTN count;
    const EFI_LOADED_IMAGE_PROTOCOL *game;
};

EFI_STATUS find_loaders(EFI_HANDLE parent, struct loaders *loaders);
void free_loaders(struct loaders *loaders);

EFI_STATUS read_entries(const struct filesystems *files, struct loaders *loaders);
EFI_STATUS add_loader(const struct filesystems *files, struct loaders *loaders,
                      const struct loader *loader);
const CHAR16 *file_name(const EFI_DEVICE_PATH_PROTOCOL *node);

#endif
