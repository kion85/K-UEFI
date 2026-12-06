#include <KUefi.h>

#pragma pack(1)
typedef struct {
  UINT32 Attributes;
  UINT16 FilePathListLength;
} KU_LOAD_OPTION_HEADER;
#pragma pack()

STATIC EFI_STATUS
KUGetGlobalVariable (
  IN CHAR16 *Name,
  OUT VOID **Data,
  OUT UINTN *Size
  )
{
  EFI_STATUS Status;
  UINT32 Attributes;

  *Data = NULL;
  *Size = 0;
  Status = gRT->GetVariable(Name, &gEfiGlobalVariableGuid, &Attributes, Size, NULL);
  if (Status != EFI_BUFFER_TOO_SMALL) {
    return Status;
  }
  *Data = AllocatePool(*Size);
  if (*Data == NULL) return EFI_OUT_OF_RESOURCES;
  Status = gRT->GetVariable(Name, &gEfiGlobalVariableGuid, &Attributes, Size, *Data);
  if (EFI_ERROR(Status)) {
    FreePool(*Data);
    *Data = NULL;
  }
  return Status;
}

STATIC VOID
KUBootName (
  IN UINT16 Entry,
  OUT CHAR16 *Name
  )
{
  UnicodeSPrint(Name, 16, L"Boot%04X", Entry);
}

STATIC EFI_STATUS
KUReadBootOrder (
  OUT UINT16 **Order,
  OUT UINTN *Count
  )
{
  EFI_STATUS Status;
  UINTN Size;
  VOID *Data;

  Status = KUGetGlobalVariable(L"BootOrder", &Data, &Size);
  if (EFI_ERROR(Status)) {
    *Order = NULL;
    *Count = 0;
    return Status;
  }
  *Order = Data;
  *Count = Size / sizeof(UINT16);
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
KUWriteBootOrder (
  IN UINT16 *Order,
  IN UINTN Count
  )
{
  return gRT->SetVariable(
                L"BootOrder",
                &gEfiGlobalVariableGuid,
                EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS,
                Count * sizeof(UINT16),
                Order
                );
}

STATIC EFI_STATUS
KUReadLoadOption (
  IN UINT16 Entry,
  OUT UINT8 **Data,
  OUT UINTN *Size
  )
{
  CHAR16 Name[16];
  KUBootName(Entry, Name);
  return KUGetGlobalVariable(Name, (VOID **)Data, Size);
}

STATIC EFI_DEVICE_PATH_PROTOCOL *
KULoadOptionPath (
  IN UINT8 *Data,
  IN UINTN Size,
  OUT CHAR16 **Description
  )
{
  KU_LOAD_OPTION_HEADER *Header;
  UINTN Offset;
  UINTN Length;

  *Description = NULL;
  if (Size < sizeof(KU_LOAD_OPTION_HEADER) + 2) return NULL;
  Header = (KU_LOAD_OPTION_HEADER *)Data;
  Offset = sizeof(KU_LOAD_OPTION_HEADER);
  Length = Offset;
  while (Length + 1 < Size && *(CHAR16 *)(Data + Length) != L'\0') {
    Length += sizeof(CHAR16);
  }
  if (Length + 1 >= Size) return NULL;
  *Description = (CHAR16 *)(Data + Offset);
  Offset = Length + sizeof(CHAR16);
  if (Offset + Header->FilePathListLength > Size) return NULL;
  return (EFI_DEVICE_PATH_PROTOCOL *)(Data + Offset);
}

STATIC CHAR16 *
KUDevicePathText (
  IN EFI_DEVICE_PATH_PROTOCOL *DevicePath
  )
{
  EFI_DEVICE_PATH_TO_TEXT_PROTOCOL *ToText;
  CHAR16 *Text;
  EFI_STATUS Status;

  if (DevicePath == NULL) return NULL;
  Status = gBS->LocateProtocol(&gEfiDevicePathToTextProtocolGuid, NULL, (VOID **)&ToText);
  if (EFI_ERROR(Status)) return NULL;
  Text = ToText->ConvertDevicePathToText(DevicePath, FALSE, FALSE);
  return Text;
}

VOID
KUBootList (
  VOID
  )
{
  UINT16 *Order;
  UINTN Count;
  UINTN Index;
  UINT8 *Data;
  UINTN Size;
  CHAR16 *Description;
  EFI_DEVICE_PATH_PROTOCOL *DevicePath;
  CHAR16 *PathText;
  UINT16 *BootNext;
  UINTN BootNextSize;
  UINT16 Timeout;
  UINTN TimeoutSize;
  UINT32 Attributes;
  EFI_STATUS Status;
  KU_LOAD_OPTION_HEADER *Header;

  Print(L"Boot Manager entries (live NVRAM)\n");
  TimeoutSize = sizeof(Timeout);
  Timeout = 0;
  Status = gRT->GetVariable(L"Timeout", &gEfiGlobalVariableGuid, &Attributes, &TimeoutSize, &Timeout);
  Print(L"Timeout: %s", !EFI_ERROR(Status) ? L"" : L"unavailable");
  if (!EFI_ERROR(Status)) Print(L"%u seconds", Timeout);
  Print(L"\n");
  BootNextSize = sizeof(*BootNext);
  BootNext = NULL;
  Status = KUGetGlobalVariable(L"BootNext", (VOID **)&BootNext, &BootNextSize);
  if (!EFI_ERROR(Status) && BootNextSize >= sizeof(UINT16)) {
    Print(L"BootNext: %04X\n", *BootNext);
    FreePool(BootNext);
  } else {
    Print(L"BootNext: not set\n");
    if (BootNext != NULL) FreePool(BootNext);
  }

  Status = KUReadBootOrder(&Order, &Count);
  if (EFI_ERROR(Status)) {
    Print(L"BootOrder: %r\n", Status);
    return;
  }
  for (Index = 0; Index < Count; Index++) {
    Data = NULL;
    Size = 0;
    Status = KUReadLoadOption(Order[Index], &Data, &Size);
    if (EFI_ERROR(Status)) {
      Print(L" %2u. Boot%04X: unreadable (%r)\n", Index, Order[Index], Status);
      continue;
    }
    Header = (KU_LOAD_OPTION_HEADER *)Data;
    DevicePath = KULoadOptionPath(Data, Size, &Description);
    Print(L" %2u. Boot%04X  %s%s\n", Index, Order[Index], Description ? Description : L"<invalid>",
          (Header->Attributes & 1) ? L"" : L" [inactive]");
    PathText = KUDevicePathText(DevicePath);
    if (PathText != NULL) {
      Print(L"     %s\n", PathText);
      FreePool(PathText);
    } else if (DevicePath != NULL) {
      Print(L"     Device path: %u bytes (text conversion unavailable)\n", Header->FilePathListLength);
    }
    FreePool(Data);
  }
  FreePool(Order);
}

EFI_STATUS
KUBootSetNext (
  IN UINT16 Entry
  )
{
  EFI_STATUS Status;
  UINT8 *Data;
  UINTN Size;

  Status = KUReadLoadOption(Entry, &Data, &Size);
  if (EFI_ERROR(Status)) return EFI_NOT_FOUND;
  FreePool(Data);
  Status = KUConfirm(L"BootNext will override the boot order for one subsequent boot.");
  if (EFI_ERROR(Status)) return Status;
  Status = gRT->SetVariable(L"BootNext", &gEfiGlobalVariableGuid,
                            EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS,
                            sizeof(Entry), &Entry);
  KULog(L"BootNext=%04X: %r", Entry, Status);
  return Status;
}

EFI_STATUS
KUBootClearNext (
  VOID
  )
{
  EFI_STATUS Status;
  Status = KUConfirm(L"Delete the current BootNext override?");
  if (EFI_ERROR(Status)) return Status;
  Status = gRT->SetVariable(L"BootNext", &gEfiGlobalVariableGuid, 0, 0, NULL);
  KULog(L"BootNext cleared: %r", Status);
  return Status;
}

EFI_STATUS
KUBootDelete (
  IN UINT16 Entry
  )
{
  EFI_STATUS Status;
  UINT16 *Order;
  UINTN Count;
  UINTN Index;
  UINTN Write;
  CHAR16 Name[16];

  if (gKU.Settings.SafeMode) return EFI_SECURITY_VIOLATION;
  Status = KUConfirm(L"This permanently deletes a UEFI boot option and removes it from BootOrder.");
  if (EFI_ERROR(Status)) return Status;
  Status = KUReadBootOrder(&Order, &Count);
  if (EFI_ERROR(Status)) return Status;
  Write = 0;
  for (Index = 0; Index < Count; Index++) {
    if (Order[Index] != Entry) Order[Write++] = Order[Index];
  }
  if (Write == Count) {
    FreePool(Order);
    return EFI_NOT_FOUND;
  }
  Status = KUWriteBootOrder(Order, Write);
  FreePool(Order);
  if (EFI_ERROR(Status)) return Status;
  KUBootName(Entry, Name);
  Status = gRT->SetVariable(Name, &gEfiGlobalVariableGuid, 0, 0, NULL);
  KULog(L"Boot%04X deleted: %r", Entry, Status);
  return Status;
}

EFI_STATUS
KUBootMove (
  IN UINT16 Entry,
  IN BOOLEAN Up
  )
{
  EFI_STATUS Status;
  UINT16 *Order;
  UINTN Count;
  UINTN Index;
  UINTN Target;
  UINT16 Temp;

  if (gKU.Settings.SafeMode) return EFI_SECURITY_VIOLATION;
  Status = KUReadBootOrder(&Order, &Count);
  if (EFI_ERROR(Status)) return Status;
  for (Index = 0; Index < Count; Index++) if (Order[Index] == Entry) break;
  if (Index == Count) { FreePool(Order); return EFI_NOT_FOUND; }
  Target = Up ? (Index == 0 ? 0 : Index - 1) : (Index + 1 >= Count ? Count - 1 : Index + 1);
  if (Target == Index) { FreePool(Order); return EFI_SUCCESS; }
  Status = KUConfirm(L"Change the persistent UEFI BootOrder?");
  if (EFI_ERROR(Status)) { FreePool(Order); return Status; }
  Temp = Order[Target]; Order[Target] = Order[Index]; Order[Index] = Temp;
  Status = KUWriteBootOrder(Order, Count);
  FreePool(Order);
  KULog(L"Boot%04X moved %s: %r", Entry, Up ? L"up" : L"down", Status);
  return Status;
}

EFI_STATUS
KUBootLaunch (
  IN UINT16 Entry
  )
{
  EFI_STATUS Status;
  UINT8 *Data;
  UINTN Size;
  CHAR16 *Description;
  EFI_DEVICE_PATH_PROTOCOL *DevicePath;
  EFI_HANDLE Image;
  UINTN ExitDataSize;
  CHAR16 *ExitData;

  Status = KUReadLoadOption(Entry, &Data, &Size);
  if (EFI_ERROR(Status)) return Status;
  DevicePath = KULoadOptionPath(Data, Size, &Description);
  if (DevicePath == NULL) { FreePool(Data); return EFI_COMPROMISED_DATA; }
  Print(L"Launching %s (Boot%04X)...\n", Description, Entry);
  Image = NULL;
  ExitData = NULL;
  ExitDataSize = 0;
  Status = gBS->LoadImage(FALSE, gKU.ImageHandle, DevicePath, NULL, 0, &Image);
  if (!EFI_ERROR(Status)) {
    Status = gBS->StartImage(Image, &ExitDataSize, &ExitData);
    if (ExitData != NULL) {
      Print(L"Exit data: %s\n", ExitData);
      FreePool(ExitData);
    }
  }
  FreePool(Data);
  KULog(L"Boot%04X launch returned: %r", Entry, Status);
  return Status;
}

EFI_STATUS
KUBootAdd (
  IN CONST CHAR16 *Description,
  IN UINTN FsIndex,
  IN CONST CHAR16 *Path
  )
{
  EFI_STATUS Status;
  EFI_HANDLE FsHandle;
  EFI_DEVICE_PATH_PROTOCOL *FilePath;
  UINT16 *Order;
  UINTN Count;
  UINTN Index;
  UINT16 Entry;
  BOOLEAN Used;
  CHAR16 Name[16];
  UINT8 *Data;
  UINTN DescriptionBytes;
  UINTN OptionSize;
  KU_LOAD_OPTION_HEADER *Header;
  UINT16 *NewOrder;
  CHAR16 Resolved[K_UEFI_MAX_PATH];

  if (gKU.Settings.SafeMode) return EFI_SECURITY_VIOLATION;
  if (Description == NULL || *Description == L'\0' || Path == NULL) return EFI_INVALID_PARAMETER;
  gKU.FsIndex = FsIndex;
  Status = KUResolvePath(Path, Resolved, sizeof(Resolved));
  if (EFI_ERROR(Status)) return Status;
  Status = KUGetFsHandle(gKU.FsIndex, &FsHandle);
  if (EFI_ERROR(Status)) return Status;
  FilePath = FileDevicePath(FsHandle, Resolved);
  if (FilePath == NULL) return EFI_OUT_OF_RESOURCES;
  Entry = 0;
  for (Index = 0; Index <= 0xffff; Index++) {
    UINTN ProbeSize;
    VOID *Probe;
    Entry = (UINT16)Index;
    KUBootName(Entry, Name);
    ProbeSize = 0;
    Probe = NULL;
    Status = KUGetGlobalVariable(Name, &Probe, &ProbeSize);
    Used = !EFI_ERROR(Status);
    if (Probe != NULL) FreePool(Probe);
    if (!Used) break;
  }
  if (Index > 0xffff) { FreePool(FilePath); return EFI_OUT_OF_RESOURCES; }
  Status = KUConfirm(L"Create a persistent Boot#### option in virtual NVRAM?");
  if (EFI_ERROR(Status)) { FreePool(FilePath); return Status; }
  DescriptionBytes = (StrLen(Description) + 1) * sizeof(CHAR16);
  OptionSize = sizeof(KU_LOAD_OPTION_HEADER) + DescriptionBytes + GetDevicePathSize(FilePath);
  Data = AllocateZeroPool(OptionSize);
  if (Data == NULL) { FreePool(FilePath); return EFI_OUT_OF_RESOURCES; }
  Header = (KU_LOAD_OPTION_HEADER *)Data;
  Header->Attributes = 1;
  Header->FilePathListLength = (UINT16)GetDevicePathSize(FilePath);
  CopyMem(Data + sizeof(*Header), Description, DescriptionBytes);
  CopyMem(Data + sizeof(*Header) + DescriptionBytes, FilePath, GetDevicePathSize(FilePath));
  FreePool(FilePath);
  KUBootName(Entry, Name);
  Status = gRT->SetVariable(Name, &gEfiGlobalVariableGuid,
                            EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS,
                            OptionSize, Data);
  FreePool(Data);
  if (EFI_ERROR(Status)) return Status;
  Status = KUReadBootOrder(&Order, &Count);
  if (Status == EFI_NOT_FOUND) { Order = NULL; Count = 0; Status = EFI_SUCCESS; }
  if (EFI_ERROR(Status)) return Status;
  NewOrder = AllocatePool((Count + 1) * sizeof(UINT16));
  if (NewOrder == NULL) { if (Order) FreePool(Order); return EFI_OUT_OF_RESOURCES; }
  if (Count) CopyMem(NewOrder, Order, Count * sizeof(UINT16));
  NewOrder[Count] = Entry;
  Status = KUWriteBootOrder(NewOrder, Count + 1);
  FreePool(NewOrder);
  if (Order) FreePool(Order);
  KULog(L"Added Boot%04X: %r", Entry, Status);
  return Status;
}

EFI_STATUS
KUBootSetTimeout (
  IN UINT16 Seconds
  )
{
  EFI_STATUS Status;
  if (gKU.Settings.SafeMode) return EFI_SECURITY_VIOLATION;
  Status = KUConfirm(L"Change the persistent OVMF boot-manager timeout?");
  if (EFI_ERROR(Status)) return Status;
  Status = gRT->SetVariable(L"Timeout", &gEfiGlobalVariableGuid,
                            EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS,
                            sizeof(Seconds), &Seconds);
  KULog(L"Boot timeout=%u: %r", Seconds, Status);
  return Status;
}

VOID
KUBootInteractive (
  VOID
  )
{
  KUHeader(L"BOOT MANAGER", L"Use the console for exact entry numbers and paths");
  KUBootList();
  Print(L"\nConsole commands:\n");
  Print(L"  bootnext 0001       bootclear         bootlaunch 0001\n");
  Print(L"  bootup 0001         bootdown 0001     bootdel 0001\n");
  Print(L"  bootadd \"Name\" fs0:\\EFI\\BOOT\\BOOTX64.EFI\n");
  Print(L"  boottimeout 5\n");
}
