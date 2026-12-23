# BOOT OR DIE

[Link to the video](https://youtu.be/xMowG6FnsDY)

A first-person dungeon shooter written in C that runs on x64 UEFI before Windows or Linux starts. Defeat the Guardian to continue booting, or press Escape to skip the game.

## Install and play

1. Download and extract `BootOrDie-x64.zip` from [Releases](https://github.com/icitry/BOOT_OR_DIE/releases).
2. In an x64 UEFI VirtualBox test VM with Secure Boot disabled, keep the OS disk attached and mount `BootOrDie.iso` in the optical drive.
3. Select the optical drive from the UEFI boot menu. For automatic startup, put the game's entry before your OS loader.

For USB boot, copy `BootOrDie.efi` to `EFI/BOOT/BOOTX64.EFI` on a FAT32 USB drive and select it from the firmware boot menu.

Press Enter to start or retry, W/S to move, A/D to turn, Space to shoot, E to open doors, H for help and M for the map.

Victory or Escape starts the OS loader. The game checks active UEFI boot entries first and looks for common Windows and Linux loaders on volumes without a registered target. For multiple targets, use Up/Down and Enter to choose.

To remove the game, restore your OS loader as the first boot entry and remove the game media.

## Build

### Ubuntu

From the repository root:

```sh
sudo apt update
sudo apt install git build-essential nasm acpica-tools uuid-dev python3 python3-venv dosfstools mtools xorriso
bash scripts/bootstrap.sh
bash scripts/build.sh RELEASE
```

### Windows

If needed, install Ubuntu 24.04 through Windows Subsystem for Linux (WSL) from an administrator PowerShell:

```powershell
wsl --install -d Ubuntu-24.04
```

From the repository root in PowerShell, open Ubuntu:

```powershell
wsl -d Ubuntu-24.04
```

Inside Ubuntu, install the build dependencies and prepare EDK II:

```sh
sudo apt update
sudo apt install git build-essential nasm acpica-tools uuid-dev python3 python3-venv dosfstools mtools xorriso
bash scripts/bootstrap.sh
exit
```

Back in PowerShell, build the release:

```powershell
.\scripts\build.ps1 -Configuration RELEASE
```

To reuse an existing EDK II checkout, set `EDK2_DIR` on Ubuntu or pass its WSL path with `-Edk2Directory` in PowerShell.

The build embeds the PNG artwork from `assets/` and outputs the EFI, bootable ISO, release ZIP and SHA-256 checksum in `dist/`.
