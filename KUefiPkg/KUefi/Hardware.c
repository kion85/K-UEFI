#include <KUefi.h>

STATIC CONST CHAR16 *
KUMemoryTypeName (
  IN UINT32 Type
  )
{
  switch (Type) {
    case EfiReservedMemoryType: return L"Reserved";
    case EfiLoaderCode: return L"Loader code";
    case EfiLoaderData: return L"Loader data";
    case EfiBootServicesCode: return L"BS code";
    case EfiBootServicesData: return L"BS data";
    case EfiRuntimeServicesCode: return L"RT code";
    case EfiRuntimeServicesData: return L"RT data";
    case EfiConventionalMemory: return L"Conventional";
    case EfiUnusableMemory: return L"Unusable";
    case EfiACPIReclaimMemory: return L"ACPI reclaim";
    case EfiACPIMemoryNVS: return L"ACPI NVS";
    case EfiMemoryMappedIO: return L"MMIO";
    case EfiMemoryMappedIOPortSpace: return L"MMIO ports";
    case EfiPalCode: return L"PAL code";
    case EfiPersistentMemory: return L"Persistent";
    default: return L"Other";
  }
}

VOID
KUFirmwareInfo (
  VOID
  )
{
  KUHeader(L"FIRMWARE INFORMATION", L"Values reported by the active UEFI system table");
  Print(L"  Product            : K-UEFI %s (%s)\n", K_UEFI_VERSION, K_UEFI_BUILD);
  Print(L"  Firmware vendor    : %s\n", gST->FirmwareVendor);
  Print(L"  Firmware revision  : 0x%08x\n", gST->FirmwareRevision);
  Print(L"  UEFI specification : %u.%u\n", gST->Hdr.Revision >> 16, gST->Hdr.Revision & 0xffff);
  Print(L"  System table rev.  : 0x%08x\n", gST->Hdr.Revision);
  Print(L"  Configuration tabs : %u\n", gST->NumberOfTableEntries);
  Print(L"  Console columns    : ");
  {
    UINTN Columns;
    UINTN Rows;
    if (!EFI_ERROR(gST->ConOut->QueryMode(gST->ConOut, gST->ConOut->Mode->Mode, &Columns, &Rows))) {
      Print(L"%u x %u text cells\n", Columns, Rows);
    } else {
      Print(L"unknown\n");
    }
  }
}

VOID
KUCpuInfo (
  VOID
  )
{
  UINT32 Eax;
  UINT32 Ebx;
  UINT32 Ecx;
  UINT32 Edx;
  UINT32 MaxLeaf;
  UINT32 Signature;
  UINT32 Brand[12];
  UINT64 Start;
  UINT64 End;
  UINT64 Frequency;

  KUHeader(L"CPU INFORMATION", L"CPUID is read directly from the virtual processor");
  AsmCpuid(0, &MaxLeaf, &Ebx, &Ecx, &Edx);
  Print(L"  Vendor             : ");
  Print(L"%c%c%c%c", Ebx & 0xff, (Ebx >> 8) & 0xff, (Ebx >> 16) & 0xff, (Ebx >> 24) & 0xff);
  Print(L"%c%c%c%c", Edx & 0xff, (Edx >> 8) & 0xff, (Edx >> 16) & 0xff, (Edx >> 24) & 0xff);
  Print(L"%c%c%c%c\n", Ecx & 0xff, (Ecx >> 8) & 0xff, (Ecx >> 16) & 0xff, (Ecx >> 24) & 0xff);
  Print(L"  Highest basic leaf : 0x%x\n", MaxLeaf);
  if (MaxLeaf >= 1) {
    AsmCpuid(1, &Eax, &Ebx, &Ecx, &Edx);
    Signature = Eax;
    Print(L"  Family / model     : %u / %u\n", ((Signature >> 8) & 0xf) + ((Signature >> 20) & 0xff), ((Signature >> 4) & 0xf) | ((Signature >> 12) & 0xf0));
    Print(L"  Stepping           : %u\n", Signature & 0xf);
    Print(L"  Logical CPU field  : %u\n", (Ebx >> 16) & 0xff);
    Print(L"  Features ECX/EDX   : %08x / %08x\n", Ecx, Edx);
    Print(L"  APIC / ACPI        : %s / %s\n", (Edx & BIT9) ? L"yes" : L"no", (Edx & BIT22) ? L"yes" : L"no");
    Print(L"  NX / PAE / MMX     : %s / %s / %s\n", L"use CPUID.80000001", (Edx & BIT6) ? L"yes" : L"no", (Edx & BIT23) ? L"yes" : L"no");
  }
  ZeroMem(Brand, sizeof(Brand));
  AsmCpuid(0x80000000, &Eax, &Ebx, &Ecx, &Edx);
  if (Eax >= 0x80000004) {
    AsmCpuid(0x80000002, &Brand[0], &Brand[1], &Brand[2], &Brand[3]);
    AsmCpuid(0x80000003, &Brand[4], &Brand[5], &Brand[6], &Brand[7]);
    AsmCpuid(0x80000004, &Brand[8], &Brand[9], &Brand[10], &Brand[11]);
    Print(L"  Brand              : %a\n", (CHAR8 *)Brand);
    AsmCpuid(0x80000001, &Eax, &Ebx, &Ecx, &Edx);
    Print(L"  Long mode / NX     : %s / %s\n", (Edx & BIT29) ? L"yes" : L"no", (Edx & BIT20) ? L"yes" : L"no");
  }
  Start = GetPerformanceCounter();
  Frequency = GetPerformanceCounterProperties(&Start, &End);
  Print(L"  Time stamp counter : %lu Hz\n", Frequency);
  Print(L"  Counter range      : 0x%lx .. 0x%lx\n", Start, End);
  Print(L"  Note               : CPU speed and feature exposure are controlled by QEMU.\n");
}

VOID
KUMemoryInfo (
  VOID
  )
{
  CHAR16 Size[64];
  EFI_STATUS Status;
  UINTN Pages;

  KUFormatSize(KUMemoryTotal(), Size, sizeof(Size));
  KUHeader(L"MEMORY INFORMATION", L"UEFI memory map and allocator");
  Print(L"  Total mapped memory: %s\n", Size);
  Status = gBS->AllocatePages(AllocateAnyPages, EfiBootServicesData, 1, (EFI_PHYSICAL_ADDRESS *)&Pages);
  if (!EFI_ERROR(Status)) {
    Print(L"  4 KiB allocation   : PASS at 0x%lx\n", (UINT64)Pages);
    gBS->FreePages((EFI_PHYSICAL_ADDRESS)Pages, 1);
  } else {
    Print(L"  4 KiB allocation   : FAIL (%r)\n", Status);
  }
  Print(L"  Page size          : %u bytes\n", EFI_PAGE_SIZE);
  Print(L"  Use MEMMAP for every memory descriptor.\n");
}

VOID
KUMemoryMap (
  VOID
  )
{
  EFI_MEMORY_DESCRIPTOR *Map;
  EFI_MEMORY_DESCRIPTOR *Entry;
  UINTN MapSize;
  UINTN MapKey;
  UINTN DescriptorSize;
  UINT32 DescriptorVersion;
  UINTN Count;
  UINTN Index;
  EFI_STATUS Status;

  MapSize = 0;
  Map = NULL;
  Status = gBS->GetMemoryMap(&MapSize, Map, &MapKey, &DescriptorSize, &DescriptorVersion);
  if (Status != EFI_BUFFER_TOO_SMALL) {
    KUStatusLine(Status);
    return;
  }
  MapSize += DescriptorSize * 8;
  Map = AllocatePool(MapSize);
  if (Map == NULL) {
    return;
  }
  Status = gBS->GetMemoryMap(&MapSize, Map, &MapKey, &DescriptorSize, &DescriptorVersion);
  if (EFI_ERROR(Status)) {
    FreePool(Map);
    KUStatusLine(Status);
    return;
  }
  Count = MapSize / DescriptorSize;
  Print(L"Descriptors: %u, size: %u, key: 0x%x\n", Count, DescriptorSize, MapKey);
  Print(L" #  Type             Physical start     End               Pages  Attributes\n");
  for (Index = 0; Index < Count; Index++) {
    Entry = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)Map + Index * DescriptorSize);
    Print(L"%3u %-16s %016lx %016lx %7lu %08lx\n",
          Index,
          KUMemoryTypeName(Entry->Type),
          Entry->PhysicalStart,
          Entry->PhysicalStart + MultU64x32(Entry->NumberOfPages, EFI_PAGE_SIZE) - 1,
          Entry->NumberOfPages,
          Entry->Attribute);
  }
  FreePool(Map);
}

VOID
KUPciList (
  VOID
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count;
  UINTN Index;
  EFI_PCI_IO_PROTOCOL *PciIo;
  UINTN Segment;
  UINTN Bus;
  UINTN Device;
  UINTN Function;
  UINT16 Vendor;
  UINT16 DeviceId;
  UINT32 ClassRev;
  UINT16 Command;

  Handles = NULL;
  Count = 0;
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiPciIoProtocolGuid, NULL, &Count, &Handles);
  if (EFI_ERROR(Status)) {
    Print(L"PCI I/O protocol: %r\n", Status);
    return;
  }
  Print(L"PCI functions: %u\n", Count);
  Print(L" #  Location       Vendor Device Class Sub Prog Rev Command\n");
  for (Index = 0; Index < Count; Index++) {
    Status = gBS->HandleProtocol(Handles[Index], &gEfiPciIoProtocolGuid, (VOID **)&PciIo);
    if (EFI_ERROR(Status)) {
      continue;
    }
    Vendor = DeviceId = Command = 0xffff;
    ClassRev = 0;
    Segment = Bus = Device = Function = 0;
    PciIo->GetLocation(PciIo, &Segment, &Bus, &Device, &Function);
    PciIo->Pci.Read(PciIo, EfiPciIoWidthUint16, PCI_VENDOR_ID_OFFSET, 1, &Vendor);
    PciIo->Pci.Read(PciIo, EfiPciIoWidthUint16, PCI_DEVICE_ID_OFFSET, 1, &DeviceId);
    PciIo->Pci.Read(PciIo, EfiPciIoWidthUint32, PCI_REVISION_ID_OFFSET, 1, &ClassRev);
    PciIo->Pci.Read(PciIo, EfiPciIoWidthUint16, PCI_COMMAND_OFFSET, 1, &Command);
    Print(L"%3u %04x:%02x:%02x.%u   %04x   %04x   %02x    %02x   %02x   %02x   %04x\n",
          Index, Segment, Bus, Device, Function, Vendor, DeviceId,
          (ClassRev >> 24) & 0xff, (ClassRev >> 16) & 0xff,
          (ClassRev >> 8) & 0xff, ClassRev & 0xff, Command);
  }
  FreePool(Handles);
}

VOID
KUBlockList (
  VOID
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count;
  UINTN Index;
  EFI_BLOCK_IO_PROTOCOL *BlockIo;
  EFI_BLOCK_IO_MEDIA *Media;
  UINT64 Bytes;
  CHAR16 Size[64];

  Handles = NULL;
  Count = 0;
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiBlockIoProtocolGuid, NULL, &Count, &Handles);
  if (EFI_ERROR(Status)) {
    Print(L"Block I/O protocol: %r\n", Status);
    return;
  }
  Print(L"Block devices: %u\n", Count);
  for (Index = 0; Index < Count; Index++) {
    Status = gBS->HandleProtocol(Handles[Index], &gEfiBlockIoProtocolGuid, (VOID **)&BlockIo);
    if (EFI_ERROR(Status) || BlockIo->Media == NULL) {
      continue;
    }
    Media = BlockIo->Media;
    Bytes = MultU64x32(Media->LastBlock + 1, Media->BlockSize);
    KUFormatSize(Bytes, Size, sizeof(Size));
    Print(L" [%u] MediaId=%u %s%s%s\n", Index,
          Media->MediaId,
          Media->RemovableMedia ? L"removable " : L"fixed ",
          Media->ReadOnly ? L"read-only " : L"writable ",
          Media->LogicalPartition ? L"logical" : L"physical");
    Print(L"     Size=%s, block=%u, last LBA=%lu, present=%s\n",
          Size, Media->BlockSize, Media->LastBlock, Media->MediaPresent ? L"yes" : L"no");
    Print(L"     Alignment=%u, I/O align=%u, logical blocks/phys=%u\n",
          Media->LowestAlignedLba, Media->IoAlign, Media->LogicalBlocksPerPhysicalBlock);
  }
  FreePool(Handles);
}

VOID
KUNetworkList (
  VOID
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count;
  UINTN Index;
  EFI_SIMPLE_NETWORK_PROTOCOL *Snp;
  EFI_SIMPLE_NETWORK_MODE *Mode;

  Handles = NULL;
  Count = 0;
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiSimpleNetworkProtocolGuid, NULL, &Count, &Handles);
  if (EFI_ERROR(Status)) {
    Print(L"Simple Network Protocol: %r\n", Status);
    return;
  }
  Print(L"Network interfaces: %u\n", Count);
  for (Index = 0; Index < Count; Index++) {
    Status = gBS->HandleProtocol(Handles[Index], &gEfiSimpleNetworkProtocolGuid, (VOID **)&Snp);
    if (EFI_ERROR(Status) || Snp->Mode == NULL) {
      continue;
    }
    Mode = Snp->Mode;
    Print(L" [%u] MAC %02x:%02x:%02x:%02x:%02x:%02x\n", Index,
          Mode->CurrentAddress.Addr[0], Mode->CurrentAddress.Addr[1],
          Mode->CurrentAddress.Addr[2], Mode->CurrentAddress.Addr[3],
          Mode->CurrentAddress.Addr[4], Mode->CurrentAddress.Addr[5]);
    Print(L"     State=%u, HW addr=%u bytes, media=%s, receive filters=0x%x\n",
          Mode->State, Mode->HwAddressSize,
          Mode->MediaPresent ? L"present" : L"missing", Mode->ReceiveFilterSetting);
    Print(L"     MTU=%u, multicast=%u, broadcast=%s\n",
          Mode->MaxPacketSize, Mode->MCastFilterCount,
          Mode->BroadcastAddress.Addr[0] == 0xff ? L"standard" : L"custom");
  }
  FreePool(Handles);
}

VOID
KUUsbList (
  VOID
  )
{
  Print(L"USB I/O handles : %u\n", KUProtocolCount(&gEfiUsbIoProtocolGuid));
  Print(L"Simple Pointer  : %s\n", gKU.Pointer != NULL ? L"available" : L"not available");
  Print(L"Absolute Pointer: %s\n", gKU.AbsPointer != NULL ? L"available" : L"not available");
  Print(L"USB topology and endpoint inspection require per-device USB I/O descriptors.\n");
}

VOID
KUGopInfo (
  VOID
  )
{
  UINTN Index;
  UINTN Size;
  EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;
  EFI_STATUS Status;

  if (gKU.Gop == NULL || gKU.Gop->Mode == NULL) {
    Print(L"Graphics Output Protocol is unavailable.\n");
    return;
  }
  Print(L"Current mode: %u, %u x %u, pixel format %u\n",
        gKU.Gop->Mode->Mode,
        gKU.Gop->Mode->Info->HorizontalResolution,
        gKU.Gop->Mode->Info->VerticalResolution,
        gKU.Gop->Mode->Info->PixelFormat);
  Print(L"Frame buffer: 0x%lx, size %lu bytes, modes %u\n",
        gKU.Gop->Mode->FrameBufferBase,
        gKU.Gop->Mode->FrameBufferSize,
        gKU.Gop->Mode->MaxMode);
  for (Index = 0; Index < gKU.Gop->Mode->MaxMode; Index++) {
    Status = gKU.Gop->QueryMode(gKU.Gop, Index, &Size, &Info);
    if (!EFI_ERROR(Status)) {
      Print(L" [%2u] %4u x %-4u format=%u pitch=%u pixels%s\n",
            Index, Info->HorizontalResolution, Info->VerticalResolution,
            Info->PixelFormat, Info->PixelsPerScanLine,
            Index == gKU.Gop->Mode->Mode ? L"  <- active" : L"");
      FreePool(Info);
    }
  }
}

EFI_STATUS
KUSetGopMode (
  IN UINTN Mode
  )
{
  EFI_STATUS Status;
  if (gKU.Gop == NULL) {
    return EFI_UNSUPPORTED;
  }
  if (Mode >= gKU.Gop->Mode->MaxMode) {
    return EFI_INVALID_PARAMETER;
  }
  Status = gKU.Gop->SetMode(gKU.Gop, Mode);
  KULog(L"GOP mode %u selected: %r", Mode, Status);
  return Status;
}

VOID
KUInputInfo (
  VOID
  )
{
  KUHeader(L"INPUT DEVICES", L"UEFI console and pointer protocols");
  Print(L"  Simple Text Input : %s\n", gST->ConIn != NULL ? L"available" : L"missing");
  Print(L"  Simple Pointer    : %s\n", gKU.Pointer != NULL ? L"available" : L"missing");
  Print(L"  Absolute Pointer  : %s\n", gKU.AbsPointer != NULL ? L"available" : L"missing");
  if (gKU.Pointer != NULL && gKU.Pointer->Mode != NULL) {
    Print(L"  Relative X/Y res  : %lu / %lu\n", gKU.Pointer->Mode->ResolutionX, gKU.Pointer->Mode->ResolutionY);
    Print(L"  Left/right buttons: %s / %s\n", gKU.Pointer->Mode->LeftButton ? L"yes" : L"no", gKU.Pointer->Mode->RightButton ? L"yes" : L"no");
    Print(L"  Z axis / wheel    : %s\n", gKU.Pointer->Mode->ResolutionZ ? L"available" : L"not available");
  }
  if (gKU.AbsPointer != NULL && gKU.AbsPointer->Mode != NULL) {
    Print(L"  Absolute X range  : %lu .. %lu\n", gKU.AbsPointer->Mode->AbsoluteMinX, gKU.AbsPointer->Mode->AbsoluteMaxX);
    Print(L"  Absolute Y range  : %lu .. %lu\n", gKU.AbsPointer->Mode->AbsoluteMinY, gKU.AbsPointer->Mode->AbsoluteMaxY);
  }
  Print(L"  QEMU hint         : use -device virtio-tablet-pci with the included VirtioInputDxe driver.\n");
}

STATIC VOID
KUPrintBooleanVariable (
  IN CHAR16 *Name
  )
{
  UINT8 Value;
  UINTN Size;
  UINT32 Attributes;
  EFI_STATUS Status;
  Size = sizeof(Value);
  Value = 0;
  Status = gRT->GetVariable(Name, &gEfiGlobalVariableGuid, &Attributes, &Size, &Value);
  if (EFI_ERROR(Status)) {
    Print(L"  %-18s: unavailable (%r)\n", Name, Status);
  } else {
    Print(L"  %-18s: %s (value %u, attributes 0x%x)\n", Name, Value ? L"yes" : L"no", Value, Attributes);
  }
}

STATIC VOID
KUPrintKeyPresence (
  IN CHAR16 *Name
  )
{
  UINTN Size;
  UINT32 Attributes;
  EFI_STATUS Status;
  Size = 0;
  Status = gRT->GetVariable(Name, &gEfiGlobalVariableGuid, &Attributes, &Size, NULL);
  Print(L"  %-18s: %s", Name, Status == EFI_BUFFER_TOO_SMALL ? L"present" : L"absent/unavailable");
  if (Status == EFI_BUFFER_TOO_SMALL) {
    Print(L", %u bytes, attributes 0x%x", Size, Attributes);
  }
  Print(L"\n");
}

VOID
KUSecurityInfo (
  VOID
  )
{
  KUHeader(L"SECURITY", L"Actual secure-boot state exposed by OVMF");
  KUPrintBooleanVariable(L"SecureBoot");
  KUPrintBooleanVariable(L"SetupMode");
  KUPrintKeyPresence(L"PK");
  KUPrintKeyPresence(L"KEK");
  KUPrintKeyPresence(L"db");
  KUPrintKeyPresence(L"dbx");
  Print(L"\n  K-UEFI safe mode   : %s\n", KUBoolean(gKU.Settings.SafeMode));
  Print(L"  Write confirmations: %s\n", KUBoolean(gKU.Settings.ConfirmWrites));
  Print(L"  K-UEFI never clears PK/KEK/db/dbx automatically.\n");
}

VOID
KUTpmInfo (
  VOID
  )
{
  EFI_TCG2_PROTOCOL *Tcg2;
  EFI_TCG2_BOOT_SERVICE_CAPABILITY Capability;
  EFI_STATUS Status;

  Status = gBS->LocateProtocol(&gEfiTcg2ProtocolGuid, NULL, (VOID **)&Tcg2);
  if (EFI_ERROR(Status)) {
    Print(L"TCG2 protocol: not present (%r). QEMU needs a configured swtpm device.\n", Status);
    return;
  }
  ZeroMem(&Capability, sizeof(Capability));
  Capability.Size = sizeof(Capability);
  Status = Tcg2->GetCapability(Tcg2, &Capability);
  if (EFI_ERROR(Status)) {
    Print(L"TCG2 GetCapability: %r\n", Status);
    return;
  }
  Print(L"Capability structure  : version %u.%u, size %u\n",
        Capability.StructureVersion.Major, Capability.StructureVersion.Minor, Capability.Size);
  Print(L"Protocol version      : %u.%u\n", Capability.ProtocolVersion.Major, Capability.ProtocolVersion.Minor);
  Print(L"TPM present           : %s\n", Capability.TPMPresentFlag ? L"yes" : L"no");
  Print(L"Hash algorithm bitmap : 0x%08x\n", Capability.HashAlgorithmBitmap);
  Print(L"Supported event logs  : 0x%08x\n", Capability.SupportedEventLogs);
  Print(L"Active PCR banks      : 0x%08x\n", Capability.ActivePcrBanks);
  Print(L"Number of PCR banks   : %u\n", Capability.NumberOfPCRBanks);
}

VOID
KUConfigurationTables (
  VOID
  )
{
  UINTN Index;
  CONST CHAR16 *Name;

  Print(L"Configuration tables: %u\n", gST->NumberOfTableEntries);
  for (Index = 0; Index < gST->NumberOfTableEntries; Index++) {
    Name = L"vendor/other";
    if (CompareGuid(&gST->ConfigurationTable[Index].VendorGuid, &gEfiAcpi20TableGuid)) Name = L"ACPI 2.0+ RSDP";
    if (CompareGuid(&gST->ConfigurationTable[Index].VendorGuid, &gEfiAcpi10TableGuid)) Name = L"ACPI 1.0 RSDP";
    if (CompareGuid(&gST->ConfigurationTable[Index].VendorGuid, &gEfiSmbiosTableGuid)) Name = L"SMBIOS 2.x";
    if (CompareGuid(&gST->ConfigurationTable[Index].VendorGuid, &gEfiSmbios3TableGuid)) Name = L"SMBIOS 3.x";
    Print(L" [%2u] %-18s %g at 0x%lx\n", Index, Name,
          &gST->ConfigurationTable[Index].VendorGuid,
          (UINT64)(UINTN)gST->ConfigurationTable[Index].VendorTable);
  }
}

VOID
KUSystemSummary (
  VOID
  )
{
  CHAR16 Size[64];
  KUFormatSize(KUMemoryTotal(), Size, sizeof(Size));
  KUHeader(L"SYSTEM OVERVIEW", L"Live machine summary");
  Print(L"  Firmware : %s, UEFI %u.%u\n", gST->FirmwareVendor, gST->Hdr.Revision >> 16, gST->Hdr.Revision & 0xffff);
  Print(L"  Memory   : %s mapped\n", Size);
  Print(L"  PCI      : %u functions\n", KUProtocolCount(&gEfiPciIoProtocolGuid));
  Print(L"  Storage  : %u block handles, %u filesystems\n", KUProtocolCount(&gEfiBlockIoProtocolGuid), KUProtocolCount(&gEfiSimpleFileSystemProtocolGuid));
  Print(L"  Network  : %u SNP interfaces\n", KUProtocolCount(&gEfiSimpleNetworkProtocolGuid));
  Print(L"  Graphics : %s\n", gKU.Gop != NULL ? L"GOP available" : L"text only");
  if (gKU.Gop != NULL) {
    Print(L"             %u x %u, mode %u\n", gKU.Gop->Mode->Info->HorizontalResolution, gKU.Gop->Mode->Info->VerticalResolution, gKU.Gop->Mode->Mode);
  }
  KUPrintTime();
}

VOID
KUDeviceSummary (
  VOID
  )
{
  KUHeader(L"DEVICE OVERVIEW", L"Connected UEFI protocol handles");
  Print(L"  PCI I/O           : %u\n", KUProtocolCount(&gEfiPciIoProtocolGuid));
  Print(L"  Block I/O         : %u\n", KUProtocolCount(&gEfiBlockIoProtocolGuid));
  Print(L"  Disk I/O          : %u\n", KUProtocolCount(&gEfiDiskIoProtocolGuid));
  Print(L"  File systems      : %u\n", KUProtocolCount(&gEfiSimpleFileSystemProtocolGuid));
  Print(L"  Simple Network    : %u\n", KUProtocolCount(&gEfiSimpleNetworkProtocolGuid));
  Print(L"  USB I/O           : %u\n", KUProtocolCount(&gEfiUsbIoProtocolGuid));
  Print(L"  Relative pointer  : %s\n", gKU.Pointer ? L"yes" : L"no");
  Print(L"  Absolute pointer  : %s\n", gKU.AbsPointer ? L"yes" : L"no");
  Print(L"  GOP               : %s\n", gKU.Gop ? L"yes" : L"no");
}

EFI_STATUS
KUDiagnosticReadTest (
  IN UINTN DiskIndex,
  IN UINTN BlockCount
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count;
  EFI_BLOCK_IO_PROTOCOL *BlockIo;
  VOID *Buffer;
  UINT64 Start;
  UINT64 End;
  UINT64 Frequency;
  UINTN Index;
  UINTN Blocks;

  Handles = NULL;
  Count = 0;
  Buffer = NULL;
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiBlockIoProtocolGuid, NULL, &Count, &Handles);
  if (EFI_ERROR(Status)) {
    return Status;
  }
  if (DiskIndex >= Count) {
    FreePool(Handles);
    return EFI_NOT_FOUND;
  }
  Status = gBS->HandleProtocol(Handles[DiskIndex], &gEfiBlockIoProtocolGuid, (VOID **)&BlockIo);
  FreePool(Handles);
  if (EFI_ERROR(Status)) {
    return Status;
  }
  if (!BlockIo->Media->MediaPresent || BlockIo->Media->BlockSize == 0) {
    return EFI_NO_MEDIA;
  }
  Blocks = BlockCount;
  if (Blocks == 0 || Blocks > 256) Blocks = 32;
  if (Blocks > BlockIo->Media->LastBlock + 1) Blocks = (UINTN)BlockIo->Media->LastBlock + 1;
  Buffer = AllocatePool(Blocks * BlockIo->Media->BlockSize);
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }
  Start = GetPerformanceCounter();
  for (Index = 0; Index < 4; Index++) {
    Status = BlockIo->ReadBlocks(BlockIo, BlockIo->Media->MediaId, 0, Blocks * BlockIo->Media->BlockSize, Buffer);
    if (EFI_ERROR(Status)) break;
  }
  End = GetPerformanceCounter();
  Frequency = GetPerformanceCounterProperties(NULL, NULL);
  FreePool(Buffer);
  if (!EFI_ERROR(Status)) {
    Print(L"Read test: PASS, %u blocks x 4, block size %u\n", Blocks, BlockIo->Media->BlockSize);
    Print(L"Counter ticks: %lu, frequency: %lu Hz\n", End - Start, Frequency);
    Print(L"Approximate time: %lu ms\n", Frequency ? DivU64x32(MultU64x32(End - Start, 1000), (UINT32)Frequency) : 0);
  }
  KULog(L"Disk %u read test: %r", DiskIndex, Status);
  return Status;
}

EFI_STATUS
KUMemoryBenchmark (
  VOID
  )
{
  UINT8 *Buffer;
  UINTN Size;
  UINT64 Start;
  UINT64 End;
  UINT64 Frequency;
  UINTN Index;

  Size = 16 * 1024 * 1024;
  Buffer = AllocatePool(Size);
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }
  Start = GetPerformanceCounter();
  for (Index = 0; Index < 8; Index++) {
    SetMem(Buffer, Size, Index & 0xff);
    CopyMem(Buffer + Size / 2, Buffer, Size / 2);
  }
  End = GetPerformanceCounter();
  Frequency = GetPerformanceCounterProperties(NULL, NULL);
  Print(L"Memory benchmark: PASS\n");
  Print(L"  Working set : %u MiB\n", Size / 1024 / 1024);
  Print(L"  Ticks       : %lu\n", End - Start);
  Print(L"  Time        : %lu ms\n", Frequency ? DivU64x32(MultU64x32(End - Start, 1000), (UINT32)Frequency) : 0);
  FreePool(Buffer);
  return EFI_SUCCESS;
}

#pragma pack(1)
typedef struct {
  UINT16 Signature;
  UINT32 FileSize;
  UINT32 Reserved;
  UINT32 Offset;
  UINT32 HeaderSize;
  INT32 Width;
  INT32 Height;
  UINT16 Planes;
  UINT16 Bits;
  UINT32 Compression;
  UINT32 ImageSize;
  INT32 XPixelsPerMeter;
  INT32 YPixelsPerMeter;
  UINT32 ColorsUsed;
  UINT32 ImportantColors;
} KU_BMP_HEADER;
#pragma pack()

EFI_STATUS
KUScreenshot (
  VOID
  )
{
  EFI_FILE_PROTOCOL *Root;
  EFI_FILE_PROTOCOL *File;
  EFI_STATUS Status;
  EFI_TIME Time;
  CHAR16 Path[128];
  KU_BMP_HEADER Header;
  UINTN Width;
  UINTN Height;
  UINTN X;
  UINTN Y;
  UINTN RowSize;
  UINTN ImageSize;
  UINTN Written;
  UINT8 *Pixels;
  UINT32 *Frame;
  UINT32 Pixel;
  UINT8 Red;
  UINT8 Green;
  UINT8 Blue;

  if (gKU.Gop == NULL || gKU.Gop->Mode == NULL) return EFI_UNSUPPORTED;
  if (gKU.Gop->Mode->Info->PixelFormat != PixelBlueGreenRedReserved8BitPerColor &&
      gKU.Gop->Mode->Info->PixelFormat != PixelRedGreenBlueReserved8BitPerColor) return EFI_UNSUPPORTED;
  Width = gKU.Gop->Mode->Info->HorizontalResolution;
  Height = gKU.Gop->Mode->Info->VerticalResolution;
  RowSize = Width * 4;
  ImageSize = RowSize * Height;
  Pixels = AllocatePool(ImageSize);
  if (Pixels == NULL) return EFI_OUT_OF_RESOURCES;
  Status = KUOpenRoot(gKU.FsIndex, &Root);
  if (EFI_ERROR(Status)) { FreePool(Pixels); return Status; }
  Status = KUMakeDirectory(L"\\EFI\\K-UEFI");
  if (EFI_ERROR(Status)) { Root->Close(Root); FreePool(Pixels); return Status; }
  ZeroMem(&Time, sizeof(Time));
  gRT->GetTime(&Time, NULL);
  UnicodeSPrint(Path, sizeof(Path), L"\\EFI\\K-UEFI\\screen-%04u%02u%02u-%02u%02u%02u.bmp",
                Time.Year, Time.Month, Time.Day, Time.Hour, Time.Minute, Time.Second);
  Status = Root->Open(Root, &File, Path, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0);
  Root->Close(Root);
  if (EFI_ERROR(Status)) { FreePool(Pixels); return Status; }
  ZeroMem(&Header, sizeof(Header));
  Header.Signature = 0x4d42;
  Header.FileSize = sizeof(Header) + ImageSize;
  Header.Offset = sizeof(Header);
  Header.HeaderSize = 40;
  Header.Width = (INT32)Width;
  Header.Height = (INT32)Height;
  Header.Planes = 1;
  Header.Bits = 32;
  Header.ImageSize = ImageSize;
  Written = sizeof(Header);
  Status = File->Write(File, &Written, &Header);
  Frame = (UINT32 *)(UINTN)gKU.Gop->Mode->FrameBufferBase;
  for (Y = Height; Y > 0 && !EFI_ERROR(Status); Y--) {
    UINT8 *Row;
    Row = Pixels + (Height - Y) * RowSize;
    for (X = 0; X < Width; X++) {
      Pixel = Frame[(Y - 1) * gKU.Gop->Mode->Info->PixelsPerScanLine + X];
      if (gKU.Gop->Mode->Info->PixelFormat == PixelBlueGreenRedReserved8BitPerColor) {
        Blue = Pixel & 0xff; Green = (Pixel >> 8) & 0xff; Red = (Pixel >> 16) & 0xff;
      } else {
        Red = Pixel & 0xff; Green = (Pixel >> 8) & 0xff; Blue = (Pixel >> 16) & 0xff;
      }
      Row[X * 4] = Blue; Row[X * 4 + 1] = Green; Row[X * 4 + 2] = Red; Row[X * 4 + 3] = 0;
    }
  }
  if (!EFI_ERROR(Status)) {
    Written = ImageSize;
    Status = File->Write(File, &Written, Pixels);
  }
  File->Flush(File);
  File->Close(File);
  FreePool(Pixels);
  if (!EFI_ERROR(Status)) Print(L"Screenshot saved to fs%u:%s\n", gKU.FsIndex, Path);
  KULog(L"Screenshot %s: %r", Path, Status);
  return Status;
}

VOID
KUPrintTime (
  VOID
  )
{
  EFI_TIME Time;
  EFI_TIME_CAPABILITIES Caps;
  EFI_STATUS Status;
  Status = gRT->GetTime(&Time, &Caps);
  if (EFI_ERROR(Status)) {
    Print(L"RTC: %r\n", Status);
    return;
  }
  if (Time.Year < 1970 || Time.Month < 1 || Time.Month > 12 ||
      Time.Day < 1 || Time.Day > 31 || Time.Hour > 23 ||
      Time.Minute > 59 || Time.Second > 59) {
    Print(L"RTC: invalid or unavailable time value\n");
    return;
  }
  Print(L"UTC/local RTC: %04u-%02u-%02u %02u:%02u:%02u, daylight=0x%x, TZ=%d\n",
        Time.Year, Time.Month, Time.Day, Time.Hour, Time.Minute, Time.Second,
        Time.Daylight, Time.TimeZone);
  Print(L"RTC resolution: %u Hz, accuracy %u ppm, sets to zero=%s\n",
        Caps.Resolution, Caps.Accuracy, Caps.SetsToZero ? L"yes" : L"no");
}

EFI_STATUS
KUSetRtc (
  IN EFI_TIME *Time
  )
{
  EFI_STATUS Status;
  if (Time == NULL || Time->Year < 1970 || Time->Month < 1 || Time->Month > 12 || Time->Day < 1 || Time->Day > 31 || Time->Hour > 23 || Time->Minute > 59 || Time->Second > 59) {
    return EFI_INVALID_PARAMETER;
  }
  Status = KUConfirm(L"This changes the QEMU virtual RTC through UEFI Runtime Services.");
  if (EFI_ERROR(Status)) return Status;
  Time->Nanosecond = 0;
  Time->TimeZone = EFI_UNSPECIFIED_TIMEZONE;
  Time->Daylight = 0;
  Status = gRT->SetTime(Time);
  KULog(L"RTC update: %r", Status);
  return Status;
}
