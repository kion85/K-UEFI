[Defines]
  PLATFORM_NAME                  = KUefiPkg
  PLATFORM_GUID                  = 76DBEC18-15A6-4A5C-998B-7122B2394C41
  PLATFORM_VERSION               = 1.0
  DSC_SPECIFICATION              = 0x00010005
  OUTPUT_DIRECTORY               = Build/KUefiPkg
  SUPPORTED_ARCHITECTURES        = X64
  BUILD_TARGETS                  = DEBUG|RELEASE|NOOPT
  SKUID_IDENTIFIER               = DEFAULT

[LibraryClasses]
  UefiApplicationEntryPoint|MdePkg/Library/UefiApplicationEntryPoint/UefiApplicationEntryPoint.inf
  UefiDriverEntryPoint|MdePkg/Library/UefiDriverEntryPoint/UefiDriverEntryPoint.inf
  StackCheckLib|MdePkg/Library/StackCheckLibNull/StackCheckLibNull.inf
  UefiLib|MdePkg/Library/UefiLib/UefiLib.inf
  BaseLib|MdePkg/Library/BaseLib/BaseLib.inf
  RegisterFilterLib|MdePkg/Library/RegisterFilterLibNull/RegisterFilterLibNull.inf
  BaseMemoryLib|MdePkg/Library/BaseMemoryLib/BaseMemoryLib.inf
  MemoryAllocationLib|MdePkg/Library/UefiMemoryAllocationLib/UefiMemoryAllocationLib.inf
  PrintLib|MdePkg/Library/BasePrintLib/BasePrintLib.inf
  DebugLib|MdePkg/Library/UefiDebugLibStdErr/UefiDebugLibStdErr.inf
  DebugPrintErrorLevelLib|MdePkg/Library/BaseDebugPrintErrorLevelLib/BaseDebugPrintErrorLevelLib.inf
  UefiBootServicesTableLib|MdePkg/Library/UefiBootServicesTableLib/UefiBootServicesTableLib.inf
  UefiRuntimeServicesTableLib|MdePkg/Library/UefiRuntimeServicesTableLib/UefiRuntimeServicesTableLib.inf
  DevicePathLib|MdePkg/Library/UefiDevicePathLib/UefiDevicePathLib.inf
  PcdLib|MdePkg/Library/BasePcdLibNull/BasePcdLibNull.inf
  TimerLib|UefiCpuPkg/Library/CpuTimerLib/BaseCpuTimerLib.inf
  VirtioLib|OvmfPkg/Library/VirtioLib/VirtioLib.inf

[PcdsFixedAtBuild]
  gUefiCpuPkgTokenSpaceGuid.PcdCpuCoreCrystalClockFrequency|0

[Components]
  KUefiPkg/KUefi/KUefi.inf
  KUefiPkg/AuroraLoader/AuroraLoader.inf
  KUefiPkg/VirtioInputDxe/VirtioInput.inf

[BuildOptions]
  MSFT:*_*_*_CC_FLAGS            = /W4 /wd4100 /wd4200 /wd4201 /wd4244 /wd4267
  GCC:*_*_*_CC_FLAGS             = -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-error=implicit-fallthrough
