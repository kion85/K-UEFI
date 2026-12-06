#include <Uefi.h>
#include <Library/UefiLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>

#define AURORA_KERNEL_PATH  L"\\EFI\\AuroraOS\\vmlinuz"
#define AURORA_INITRD_PATH  L"\\EFI\\AuroraOS\\initramfs.gz"

/**
  Verify that a regular file exists on an ESP before passing its device path
  to LoadImage.  This turns missing payloads into a useful error instead of an
  opaque EFI_NOT_FOUND from the firmware's image loader.
**/
STATIC
EFI_STATUS
AuroraFileExists (
  IN EFI_FILE_PROTOCOL  *Root,
  IN CONST CHAR16       *Path
  )
{
  EFI_STATUS        Status;
  EFI_FILE_PROTOCOL *File;

  File = NULL;
  Status = Root->Open (Root, &File, (CHAR16 *)Path, EFI_FILE_MODE_READ, 0);
  if (!EFI_ERROR (Status) && (File != NULL)) {
    File->Close (File);
  }
  return Status;
}

STATIC
VOID
AuroraPrintError (
  IN CONST CHAR16  *Operation,
  IN EFI_STATUS    Status
  )
{
  Print (L"AuroraOS: %s failed: %r (0x%lx)\n", Operation, Status, (UINT64)Status);
}

/**
  Locate the ESP containing AuroraOS and start the Linux EFI stub directly.

  No GRUB, UEFI Shell, ISO, or external bootloader is involved.  The kernel and
  initramfs live beside this loader; the writable ext4 root is attached by QEMU
  as /dev/vda.  LoadOptions remain valid until StartImage returns or Linux calls
  ExitBootServices.
**/
EFI_STATUS
EFIAPI
AuroraLoaderEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  STATIC CHAR16             LoadOptions[] =
    L"initrd=\\EFI\\AuroraOS\\initramfs.gz "
    L"root=/dev/vda rw rootfstype=ext4 "
    L"console=ttyS0,115200 console=tty0 "
    L"loglevel=4 aurora.boot=k-uefi";
  EFI_STATUS                Status;
  EFI_HANDLE                *Handles;
  UINTN                     HandleCount;
  UINTN                     Index;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *FileSystem;
  EFI_FILE_PROTOCOL         *Root;
  EFI_DEVICE_PATH_PROTOCOL  *KernelPath;
  EFI_HANDLE                KernelImage;
  EFI_LOADED_IMAGE_PROTOCOL *LoadedImage;
  UINTN                     ExitDataSize;
  CHAR16                    *ExitData;
  BOOLEAN                   Found;

  Handles = NULL;
  HandleCount = 0;
  KernelPath = NULL;
  KernelImage = NULL;
  LoadedImage = NULL;
  ExitData = NULL;
  ExitDataSize = 0;
  Found = FALSE;
  Status = EFI_NOT_FOUND;

  Print (L"\nAuroraOS native UEFI loader\n");
  Print (L"Kernel: %s\nInitramfs: %s\n\n", AURORA_KERNEL_PATH, AURORA_INITRD_PATH);

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiSimpleFileSystemProtocolGuid,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    AuroraPrintError (L"Locating EFI filesystems", Status);
    return Status;
  }

  for (Index = 0; Index < HandleCount; ++Index) {
    FileSystem = NULL;
    Root = NULL;
    Status = gBS->HandleProtocol (
                    Handles[Index],
                    &gEfiSimpleFileSystemProtocolGuid,
                    (VOID **)&FileSystem
                    );
    if (EFI_ERROR (Status) || (FileSystem == NULL)) {
      continue;
    }
    Status = FileSystem->OpenVolume (FileSystem, &Root);
    if (EFI_ERROR (Status) || (Root == NULL)) {
      continue;
    }
    Status = AuroraFileExists (Root, AURORA_KERNEL_PATH);
    if (!EFI_ERROR (Status)) {
      Status = AuroraFileExists (Root, AURORA_INITRD_PATH);
    }
    Root->Close (Root);
    if (EFI_ERROR (Status)) {
      continue;
    }

    Found = TRUE;
    KernelPath = FileDevicePath (Handles[Index], AURORA_KERNEL_PATH);
    if (KernelPath == NULL) {
      Status = EFI_OUT_OF_RESOURCES;
      AuroraPrintError (L"Allocating the kernel device path", Status);
      break;
    }

    Status = gBS->LoadImage (
                    FALSE,
                    ImageHandle,
                    KernelPath,
                    NULL,
                    0,
                    &KernelImage
                    );
    if (EFI_ERROR (Status)) {
      AuroraPrintError (L"Loading vmlinuz", Status);
      break;
    }

    Status = gBS->HandleProtocol (
                    KernelImage,
                    &gEfiLoadedImageProtocolGuid,
                    (VOID **)&LoadedImage
                    );
    if (EFI_ERROR (Status) || (LoadedImage == NULL)) {
      if (!EFI_ERROR (Status)) {
        Status = EFI_UNSUPPORTED;
      }
      AuroraPrintError (L"Reading EFI loaded-image data", Status);
      gBS->UnloadImage (KernelImage);
      KernelImage = NULL;
      break;
    }

    LoadedImage->LoadOptions = LoadOptions;
    LoadedImage->LoadOptionsSize = sizeof (LoadOptions);
    Print (L"Starting the AuroraOS Linux kernel...\n");
    Status = gBS->StartImage (KernelImage, &ExitDataSize, &ExitData);
    if ((ExitData != NULL) && (ExitDataSize != 0)) {
      Print (L"Kernel exit data: %s\n", ExitData);
      FreePool (ExitData);
      ExitData = NULL;
    }
    if (EFI_ERROR (Status)) {
      AuroraPrintError (L"Starting vmlinuz", Status);
    } else {
      Print (L"AuroraOS kernel returned to the loader.\n");
    }
    gBS->UnloadImage (KernelImage);
    KernelImage = NULL;
    break;
  }

  if (KernelPath != NULL) {
    FreePool (KernelPath);
  }
  if (Handles != NULL) {
    FreePool (Handles);
  }
  if (!Found) {
    Print (L"AuroraOS payload was not found on any EFI filesystem.\n");
    Print (L"Expected %s and %s.\n", AURORA_KERNEL_PATH, AURORA_INITRD_PATH);
    Status = EFI_NOT_FOUND;
  }
  return Status;
}
