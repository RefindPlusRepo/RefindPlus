/*
 * Main/main.c
 * Main code for the boot menu
 *
 * Copyright (c) 2006-2010 Christoph Pfisterer
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *  * Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 *  * Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the
 *    distribution.
 *
 *  * Neither the name of Christoph Pfisterer nor the names of the
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
/*
 * Modifications for rEFInd Copyright (c) 2012-2023 Roderick W. Smith
 *
 * Modifications distributed under the terms of the GNU General Public
 * License (GPL) version 3 (GPLv3), or (at your option) any later version.
 */
/**
** Modified for RefindPlus
** Copyright (c) 2020-2026 Dayo Akanji (sf.net/u/dakanji/profile)
** Portions Copyright (c) 2021 Joe van Tunen (joevt@shaw.ca)
**
** Modifications distributed under the preceding terms.
**/

#include "global.h"
#include "icns.h"
#include "lib.h"
#include "mok.h"
#include "menu.h"
#include "scan.h"
#include "apple.h"
#include "config.h"
#include "install.h"
#include "screenmgt.h"
#include "mystrings.h"
#include "badram_tag.h"
#include "launch_efi.h"
#include "launch_legacy.h"
#include "driver_support.h"
#include "security_policy.h"
#include "../include/version.h"
#include "../include/refit_call_wrapper.h"
#include "../libeg/efiConsoleControl.h"
#include "../libeg/efiUgaDraw.h"
#include "../libeg/libeg.h"

#ifndef __REFIT_SBAT_
#  define __REFIT_SBAT_
#  if defined(__APPLE__)
__attribute__((used, section("__SBAT,__sbat"), visibility("default")))
#  else
__attribute__((used, section(".sbat"), visibility("default")))
#  endif

const char sbat_section[] =
"sbat,1,SBAT Version,sbat,1,https://github.com/rhboot/shim/blob/main/SBAT.md\n"
"refindplus,1,Dayo Akanji,refindplus," VERSION_STRING_ASCII ",https://github.com/refindplusrepo\n"
"refindplus.user,1,A User,refindplus_user,1.0.0,https://example.org/\n";

// Shield 'sbat_section' from garbage collection
__attribute__((used))
volatile static const void *force_sbat_link = &sbat_section;
#endif

#ifndef __MAKEWITH_GNUEFI
#define LibLocateProtocol EfiLibLocateProtocol
#endif

INT16 NowYear   = 0;
INT16 NowMonth  = 0;
INT16 NowDay    = 0;
INT16 NowHour   = 0;
INT16 NowMinute = 0;
INT16 NowSecond = 0;

REFIT_MENU_SCREEN *MainMenu = NULL;

REFIT_CONFIG GlobalConfig = {
    .DirectBoot                =                   FALSE,
    .CustomScreenBG            =                   FALSE,
    .TextOnly                  =                   FALSE,
    .DeepLegacyScan            =                   FALSE,
    .RansomDrives              =                   FALSE,
    .EnableAndLockVMX          =                   FALSE,
    .EnableMouse               =                   FALSE,
    .EnableTouch               =                   FALSE,
    .PersistBootArgs           =                   FALSE,
    .UseNvram                  =                   FALSE,
    .TransientBoot             =                   FALSE,
    .HiddenIconsIgnore         =                   FALSE,
    .HiddenIconsExternal       =                   FALSE,
    .HiddenIconsPrefer         =                   FALSE,
    .UseTextRenderer           =                   FALSE,
    .PreferUGA                 =                   FALSE,
    .PassUgaThrough            =                   FALSE,
    .PassGopThrough            =                    TRUE,
    .SetConsoleGOP             =                    TRUE,
    .ReloadGOP                 =                    TRUE,
    .DirectGOP                 =                   FALSE,
    .NormaliseCSR              =                   FALSE,
    .ShutdownAfterTimeout      =                   FALSE,
    .Install                   =                   FALSE,
    .WriteSystemdVars          =                   FALSE,
    .UnicodeCollation          =                   FALSE,
    .HandleVentoy              =                   FALSE,
    .MitigatePrimedBuffer      =                   FALSE,
    .ContinueOnWarning         =                   FALSE,
    .ForceTRIM                 =                   FALSE,
    .DisableCheckAMFI          =                   FALSE,
    .DisableCheckCompat        =                   FALSE,
    .DisableNvramPanicLog      =                   FALSE,
    .DecoupleKeyF10            =                   FALSE,
    .NvramProtectEx            =                   FALSE,
    .GzippedLoaders            =                   FALSE,
    .SupplyUEFI                =                   FALSE,
    .SupplyNVME                =                   FALSE,
    .SupplyAPFS                =                    TRUE,
    .SyncAPFS                  =                    TRUE,
    .NvramProtect              =                    TRUE,
    .ScanAllESP                =                    TRUE,
    .ScanAllLinux              =                    TRUE,
    .FoldLinuxKernels          =                    TRUE,
    .BootLogoScale             =                    TRUE,
    .BootLogoClear             =                    TRUE,
    .BadRamTagQwik             =                    TRUE,
    .RescanDXE                 =                    TRUE,
    .HiddenTags                =                    TRUE,
    .LegacySync                =                    TRUE,
    .HelpIcon                  =                    TRUE,
    .HelpSize                  =                    TRUE,
    .HelpText                  =                    TRUE,
    .SetAppleFB                =                    TRUE,
    .BannerScale               =          BANNER_NOSCALE,
    .GraphicsFor               =       GRAPHICS_FOR_NONE,
    .LegacyType                =        LEGACY_TYPE_NONE,
    .RequestedTextMode         =   DONT_CHANGE_TEXT_MODE,
    .RequestedScreenWidth      =                       0,
    .RequestedScreenHeight     =                       0,
    .BannerBottomEdge          =                       0,
    .DisableBootLogo           =                       0,
    .HideUIFlags               =                       0,
    .SyncTrust                 =                       0,
    .MaxTags                   =                       0,
    .ScanDelay                 =                       0,
    .SyncNVram                 =                       0,
    .MouseSpeed                =                       4,
    .NvramVariableLimit        =                       0,
    .ScreensaverTime           =                       0,
    .Timeout                   =                       0,
    .ScaleUI                   =                       0,
    .LogLevel                  =                       0,
    .DynamicCSR                =                       0,
    .RowIconsMove              =                       0,
    .RowIconsTune              =                       0,
    .RowToolsTune              =                       0,
    .BadRamTagType             =                       0,
    .ScreenR                   =                      -1,
    .ScreenG                   =                      -1,
    .ScreenB                   =                      -1,
    .MaxSnapshots              =                      10,
    .DiscoveredRoot            =                    NULL,
    .SelfDevicePath            =                    NULL,
    .ScreenBackground          =                    NULL,
    .BadRamTagList             =                    NULL,
    .ToolLocations             =                    NULL,
    .ToolLocationsExtra        =                    NULL,
    .ConfigFilename            =                    NULL,
    .BannerFileName            =                    NULL,
    .SelectionSmallFileName    =                    NULL,
    .SelectionBigFileName      =                    NULL,
    .DefaultSelection          =                    NULL,
    .AlsoScan                  =                    NULL,
    .DontScanVolumes           =                    NULL,
    .DontScanDirs              =                    NULL,
    .DontScanFiles             =                    NULL,
    .DontScanTools             =                    NULL,
    .DontScanFirmware          =                    NULL,
    .WindowsRecoveryFiles      =                    NULL,
    .MacOSRecoveryFiles        =                    NULL,
    .FollowSymlinks            =                    NULL,
    .DriverDirs                =                    NULL,
    .IconsDir                  =                    NULL,
    .SetBootArgs               =                    NULL,
    .LinuxPrefixes             =                    NULL,
    .LinuxMatchPatterns        =                    NULL,
    .ExtraKernelVersionStrings =                    NULL,
    .SpoofOSXVersion           =                    NULL,
    .CsrValues                 =                    NULL,
    .IconSizes = {
        DEFAULT_BIG_ICON_SIZE / 4,
        DEFAULT_SMALL_ICON_SIZE,
        DEFAULT_BIG_ICON_SIZE,
        DEFAULT_MOUSE_SIZE
    },
    .ShowTools = {
        0, 0, 0, 0, 0,
        0, 0, 0, 0, 0,
        0, 0, 0, 0, 0,
        0, 0, 0, 0
    }
};

UINTN                  AppleFramebuffers    =                     0;
UINTN                  EfiMajorVersion      =                     0;
UINT32                 AccessFlagsBoot      =     ACCESS_FLAGS_BOOT;
UINT32                 AccessFlagsFull      =     ACCESS_FLAGS_FULL;
CHAR16                *FlagCSM              =                  NULL;
CHAR16                *ArchType             =                  NULL;
CHAR16                *ThisDevKit           =                  NULL;
CHAR16                *OurToolTag           =                  NULL;
CHAR16                *OurFlagTag           =                  NULL;
CHAR16                *OurTypeTag           =                  NULL;
CHAR16                *VendorInfo           =                  NULL;
CHAR16                *gHiddenTools         =                  NULL;
CHAR16                *AllToolLocations     =                  NULL;
CHAR16                *ErrorTagBadRAM       =                  NULL;
BOOLEAN                gKernelStarted       =                 FALSE;
BOOLEAN                KeepTrustChain       =                 FALSE;
BOOLEAN                IsBoot               =                 FALSE;
BOOLEAN                WarnOC               =                 FALSE;
BOOLEAN                RunningOC            =                 FALSE;
BOOLEAN                ProtectOn            =                 FALSE;
BOOLEAN                PointerSet           =                 FALSE;
BOOLEAN                ConfigWarn           =                 FALSE;
BOOLEAN                OverrideSB           =                 FALSE;
BOOLEAN                OneMainLoop          =                 FALSE;
BOOLEAN                BlockRescan          =                 FALSE;
BOOLEAN                NativeLogger         =                 FALSE;
BOOLEAN                IconScaleSet         =                 FALSE;
BOOLEAN                ExtremeHiDPI         =                 FALSE;
BOOLEAN                AppleFirmware        =                 FALSE;
BOOLEAN                FlushFailedTag       =                 FALSE;
BOOLEAN                FlushFailReset       =                 FALSE;
BOOLEAN                WarnTagBadRAM        =                 FALSE;
BOOLEAN                WarnVersionEFI       =                 FALSE;
BOOLEAN                WarnRevisionUEFI     =                 FALSE;
BOOLEAN                WarnMissingQVInfo    =                 FALSE;
BOOLEAN                VarNoCheckCompat     =                 FALSE;
BOOLEAN                VarNoCheckAMFI       =                 FALSE;
BOOLEAN                VarDisablePanicLog   =                 FALSE;
BOOLEAN                SecureBootFailure    =                 FALSE;
EG_PIXEL               BGColorFail          =             COLOR_RED;
EG_PIXEL               BGColorWarn          =           COLOR_AMBER;
EG_PIXEL               BGColorBase          =       COLOR_LIGHTBLUE;
EFI_GUID               RefindPlusGuid       =       REFINDPLUS_GUID;
EFI_GUID               RefindPlusOldGuid    =   REFINDPLUS_OLD_GUID;
EFI_GUID               OpenCoreVendorGuid   =  OPENCORE_VENDOR_GUID;
EFI_GUID               MicrosoftVendorGuid  = MICROSOFT_VENDOR_GUID;
EFI_SET_VARIABLE       OrigSetVariableRT    =                  NULL;
EFI_OPEN_PROTOCOL      OrigOpenProtocolBS   =                  NULL;

UINTN                  RecoveryMacEntryItemsCount            =    0;
UINTN                  RecoveryWinEntryItemsCount            =    0;
UINTN                  MemTestEntryItemsCount                =    0;
UINTN                  NetBootEntryItemsCount                =    0;
UINTN                  ShellEntryItemsCount                  =    0;
UINTN                  MOKEntryItemsCount                    =    0;
UINTN                  GDiskEntryItemsCount                  =    0;
UINTN                  GPTSyncEntryItemsCount                =    0;
UINTN                  FwUpdateEntryItemsCount               =    0;

LOADER_ENTRY         **RecoveryMacEntryItems                 = NULL;
LOADER_ENTRY         **RecoveryWinEntryItems                 = NULL;
LOADER_ENTRY         **MemTestEntryItems                     = NULL;
LOADER_ENTRY         **NetBootEntryItems                     = NULL;
LOADER_ENTRY         **ShellEntryItems                       = NULL;
LOADER_ENTRY         **MOKEntryItems                         = NULL;
LOADER_ENTRY         **GDiskEntryItems                       = NULL;
LOADER_ENTRY         **GPTSyncEntryItems                     = NULL;
LOADER_ENTRY         **FwUpdateEntryItems                    = NULL;

#define NVRAM_SIZE_THRESHOLD                                  (1023)
#define MAX_LEN_FILENAME                                       (512)

#define RP_NVRAM_VARIABLES L"PreviousBoot,HiddenTags,HiddenTools,HiddenLegacy,HiddenFirmware,BadRamTag"

#define BOOT_FIX_STR_01    L"Disable AMFI Check"
#define BOOT_FIX_STR_02    L"Disable Compatibility Check"
#define BOOT_FIX_STR_03    L"Disable Panic Logs in nvRAM"

extern VOID              InitBooterLog (VOID);

extern EFI_STATUS        AmendSysTable (VOID);
extern EFI_STATUS        RefitApfsConnectDevices (VOID);
extern EFI_STATUS EFIAPI NvmExpressLoad (
    IN EFI_HANDLE         ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
);

#ifdef __MAKEWITH_TIANO
extern VOID              OcUnblockUnmountedPartitions (VOID);
#endif

extern INTN                          LogLevelConfig;

extern EFI_FILE_PROTOCOL            *gVarsDir;

extern BOOLEAN                       HasMacOS;
extern BOOLEAN                       SetSysTab;
extern BOOLEAN                       ShimFound;
extern BOOLEAN                       SecureFlag;
extern BOOLEAN                       SelfVolSet;
extern BOOLEAN                       SelfVolRun;
extern BOOLEAN                       ForceTextOnly;
extern BOOLEAN                       NormaliseCall;
extern BOOLEAN                       SubScreenBoot;
extern BOOLEAN                       ForceRescanDXE;
extern BOOLEAN                       GraphicsScreenDirty;

extern EFI_UGA_DRAW_PROTOCOL        *UGADraw;
extern EFI_GRAPHICS_OUTPUT_PROTOCOL *GOPDraw;


//
// Misc functions
//

#ifdef __MAKEWITH_TIANO
static
EFI_STATUS CheckStatusOC (VOID) {
  EFI_STATUS   Status;
  VOID        *Bootstrap;
  EFI_GUID     GuidBootstrapOC = OC_BOOTSTRAP_GUID_VALUE;


  RunningOC = FALSE;
  Bootstrap =  NULL;
  Status = REFIT_CALL_3_WRAPPER(
      gBS->LocateProtocol, &GuidBootstrapOC,
      NULL, &Bootstrap
  );
  if (EFI_ERROR(Status)) {
      return EFI_NOT_STARTED;
  }

  RunningOC = TRUE;
  return EFI_ALREADY_STARTED;
} // static EFI_STATUS CheckStatusOC()
#endif

#if REFIT_DEBUG > 0
static
VOID UnexpectedReturn (
    CHAR16 *ItemType
) {
    CHAR16 *MsgStr;


    MsgStr = PoolPrint (
        L"Unexpected Return from %s",
        ItemType
    );
    ALT_LOG(1, LOG_STAR_SEPARATOR, L"%s", MsgStr);
    LOG_MSG("** WARN: %s", MsgStr);
    LOG_MSG("\n\n");
    MY_FREE_POOL(MsgStr);
} // static VOID UnexpectedReturn()
#endif

static
VOID InitRotateCSR (VOID) {
    #if REFIT_DEBUG > 0
    CHAR16            *MsgStr;
    #endif

    BOOLEAN            Confirmed;


    Confirmed = ConfirmRotate();
    if (!Confirmed) {
        #if REFIT_DEBUG > 0
        MsgStr = L"Aborted CSR Rotation";
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        ALT_LOG(1, LOG_LINE_THIN_SEP, L"%s", MsgStr);
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        LOG_MSG("%s  *** %s", OffsetNext, MsgStr);
        LOG_MSG("\n\n");
        #endif

        // Early Exit
        return;
    }

    // Rotate CSR and Unset DynamicCSR if active
    // Do not Normalise CSR
    RotateCsrValue (TRUE);
} // static VOID InitRotateCSR()

static
VOID InitMainMenu (VOID) {
    REFIT_MENU_SCREEN MainMenuSrc = {
        MAIN_MENU_NAME,
        NULL, 0,
        NULL, 0,
        NULL, 0,
        L"Automatic Boot",
        SUBSCREEN_HINT1,
        L"Press 'Insert', 'Tab', or 'F2' for more options. Press 'Esc' or 'Backspace' to refresh the screen"
    };

    MainMenu = CopyMenuScreen (&MainMenuSrc);
    MainMenu->TimeoutSeconds = GlobalConfig.Timeout;
} // static VOID InitMainMenu()

static
EFI_STATUS StoreBootArgsNvram (
    IN  VOID    *VariableData OPTIONAL
) {
    EFI_STATUS   Status;
    UINTN        VariableSize;
    UINTN        OldSize;
    VOID        *OldBuf;
    UINT32       Attributes;
    BOOLEAN      SettingMatch;


    OldSize = 0;
    OldBuf  = NULL;
    Status  = EFI_LOAD_ERROR;

    if (VariableData == NULL) {
        VariableSize = 0;
    }
    else {
        VariableSize = AsciiStrSize (
            (CHAR8 *) VariableData
        );
        if (VariableSize == 0) {
            VariableData = NULL;
        }
    }

    if (VariableSize != 0) {
        Status = GetHardwareNvramVariable (
            L"boot-args",
            &AppleBootGuid,
            &OldBuf, &OldSize
        );
        if (EFI_ERROR(Status) && Status != EFI_NOT_FOUND) {
            // Early Return
            return Status;
        }
    }

    SettingMatch = FALSE;
    if (!EFI_ERROR(Status)) {
        if (VariableSize != 0) {
            // Check for match
            SettingMatch = (
                VariableSize == OldSize &&
                CompareMem (
                    VariableData,
                    OldBuf,
                    VariableSize
                ) == 0
            );
        }
        MY_FREE_POOL(OldBuf);

        if (SettingMatch) {
            // Early Return
            return EFI_ALREADY_STARTED;
        }
    }

    // Store the new value
    Attributes = EFI_VARIABLE_BOOTSERVICE_ACCESS|EFI_VARIABLE_RUNTIME_ACCESS;
    if (GlobalConfig.PersistBootArgs) {
        Attributes |= EFI_VARIABLE_NON_VOLATILE;
    }
    Status = OrigSetVariableRT (
        L"boot-args", &AppleBootGuid,
        Attributes, VariableSize, VariableData
    );

    return Status;
} // static EFI_STATUS StoreBootArgsNvram()

static
EFI_STATUS EFIAPI gRTSetVariableEx (
    IN  CHAR16     *VariableName,
    IN  EFI_GUID   *VendorGuid,
    IN  UINT32      Attributes,
    IN  UINTN       VariableSize,
    IN  VOID       *VariableData OPTIONAL
) {
    #if REFIT_DEBUG > 0
    CHAR16         *MsgStr;
    CHAR16         *LogStatus;
    CHAR16         *LogNameTmp;   // Do *NOT* Free
    CHAR16         *LogNameFull;
    BOOLEAN         ForceNative;
    static BOOLEAN  FirstTimeLog = TRUE;
    #endif

    EFI_STATUS      Status;
    BOOLEAN         CurPolicyOEM;
    BOOLEAN         IsVendorMS;
    BOOLEAN         RevokeVar;
    BOOLEAN         HardNVram;
    BOOLEAN         FlagBlock;
    BOOLEAN         BlockCert;
    BOOLEAN         BlockUEFI;
    BOOLEAN         BlockSize;
    BOOLEAN         BlockNext;


    if (Attributes   ==   0  ||
        VendorGuid   == NULL ||
        VariableName == NULL
    ) {
        return EFI_INVALID_PARAMETER;
    }

    RevokeVar = (VariableData == NULL && VariableSize == 0);
    IsVendorMS = GuidsAreEqual (
        VendorGuid,
        &MicrosoftVendorGuid
    );
    CurPolicyOEM = (
        IsVendorMS &&
        !AppleFirmware &&
        (
            MyStriCmp (VariableName, L"CurrentPolicy") ||
            MyStriCmp (VariableName, L"CurrentActivePolicy")
        )
    );
    HardNVram = (
        (Attributes & EFI_VARIABLE_NON_VOLATILE) == EFI_VARIABLE_NON_VOLATILE
    );

    #if REFIT_DEBUG > 0
    ForceNative = FALSE;
    #endif

    BlockCert = FALSE;
    BlockUEFI = FALSE;
    BlockSize = FALSE;
    BlockNext = FALSE;

    if (GlobalConfig.NvramProtect) {
        if (!RevokeVar) {
            // DA-TAG: Always block UEFI Win stuff on Apple firmware
            //         That is, without considering storage volatility
            BlockUEFI = (
                AppleFirmware && (
                    IsVendorMS || MyStrStr (VariableName, L"UnlockID")
                )
            );
        }

        if (!RevokeVar && !BlockUEFI) {
            BlockCert = (
                AppleFirmware && HardNVram &&
                (
                    (
                        GuidsAreEqual (VendorGuid, &gEfiGlobalVariableGuid) &&
                        (
                            MyStriCmp (VariableName, L"PK" ) || /* EFI_PLATFORM_KEY_NAME     */
                            MyStriCmp (VariableName, L"KEK")    /* EFI_KEY_EXCHANGE_KEY_NAME */
                        )
                    ) || (
                        GuidsAreEqual (VendorGuid, &gEfiImageSecurityDatabaseGuid) &&
                        (
                            MyStriCmp (VariableName, L"db" ) || /* EFI_IMAGE_SECURITY_DATABASE0 */
                            MyStriCmp (VariableName, L"dbx") || /* EFI_IMAGE_SECURITY_DATABASE1 */
                            MyStriCmp (VariableName, L"dbt") || /* EFI_IMAGE_SECURITY_DATABASE2 */
                            MyStriCmp (VariableName, L"dbr")    /* EFI_IMAGE_SECURITY_DATABASE3 */
                        )
                    )
                )
            );
        }

        if (!RevokeVar && !BlockUEFI && !BlockCert) {
            BlockSize = (
                AppleFirmware && HardNVram &&
                VariableSize > GlobalConfig.NvramVariableLimit &&
                GlobalConfig.NvramVariableLimit > NVRAM_SIZE_THRESHOLD
            );
        }

        if (!RevokeVar && !BlockUEFI && !BlockCert && !BlockSize) {
            BlockNext = MyStriCmp (
                VariableName, L"BootNext"
            );
        }
    }

    FlagBlock = (
        BlockUEFI || BlockCert || BlockSize || BlockNext
    );

    Status = (FlagBlock)
        ? EFI_SUCCESS : SetHardwareNvramVariable (
        VariableName, VendorGuid,
        Attributes, VariableSize, VariableData
    );

    #if REFIT_DEBUG > 0
    /* Enable Forced Native Logging */
    MY_NATIVELOGGER_SET;

    if (gKernelStarted) {
        LogStatus = NULL;
    }
    else {
        LogStatus = PoolPrint (
            L"%r",
            (FlagBlock) ? EFI_ACCESS_DENIED : Status
        );
        LimitStringLength (LogStatus, 18);
    }

    if (!gKernelStarted) {
        LogNameTmp = NULL;
        if (GuidsAreEqual (VendorGuid, &gEfiImageSecurityDatabaseGuid)) {
            if (0);
            else if (MyStriCmp (VariableName, L"db" )) LogNameTmp = L"EFI_IMAGE_SECURITY_DATABASE0";
            else if (MyStriCmp (VariableName, L"dbx")) LogNameTmp = L"EFI_IMAGE_SECURITY_DATABASE1";
            else if (MyStriCmp (VariableName, L"dbt")) LogNameTmp = L"EFI_IMAGE_SECURITY_DATABASE2";
            else if (MyStriCmp (VariableName, L"dbr")) LogNameTmp = L"EFI_IMAGE_SECURITY_DATABASE3";
            else if (MyStriCmp (VariableName, L"KEK")) LogNameTmp = L"EFI_KEY_EXCHANGE_KEY_NAME"   ;
            else if (MyStriCmp (VariableName, L"PK" )) LogNameTmp = L"EFI_PLATFORM_KEY_NAME"       ;
        }

        LogNameFull = StrDuplicate (
            (LogNameTmp) ? LogNameTmp : VariableName
        );
        LimitStringLength (LogNameFull, 32);

        MsgStr = PoolPrint (
            L"%s %s ... %18s:- '%s'  :::  %-32s  ***  Size: %5d byte%s%s",
            NVRAM_LOG_SET,
            NVRAM_HARDWARE,
            LogStatus,
            (BlockUEFI)
                ? L"WindowsCert"
                : (BlockCert)
                    ? L"GeneralCert"
                    : (BlockSize)
                        ? L"OversizeItem"
                        : (CurPolicyOEM)
                            ? L"MyPolicyOEM"
                            : (BlockNext)
                                ? L"RestartNext"
                                : (HardNVram)
                                    ? L"RegularItem" : L"NotFiltered",
            LogNameFull,
            VariableSize,
            (
                VariableSize == 1
            ) ? L" " : (
                RevokeVar
            ) ? L"s  ---  Invalidated" : L"s",
            (
                HardNVram
            ) ? L"  ***  NonVolatile" : L""
        );

        if (!FirstTimeLog) {
            LOG_MSG("\n");
        }
        LOG_MSG("%s", MsgStr);
        FirstTimeLog = FALSE;

        MY_FREE_POOL(MsgStr);
        MY_FREE_POOL(LogStatus);
        MY_FREE_POOL(LogNameFull);
    }

    /* Disable Forced Native Logging */
    MY_NATIVELOGGER_OFF;
    #endif

    // DA-TAG: Do *NOT* remove existing OEM "CurrentPolicy" (As per OpenCore).
    //         ProtectNvram limited to Apple firmware, so not strictly needed.
    //         However, best to add filter now in case that changes in future.
    //         NB: Apple firmware excluded when defining CurPolicyOEM earlier.
    //
    // Clear any previously saved instances of blocked variable
    // - Excluding "BlockNext"
    if (!CurPolicyOEM && (BlockUEFI || BlockCert || BlockSize)) {
        OrigSetVariableRT (
            VariableName, VendorGuid,
            Attributes, 0, NULL
        );
    }

    if (Status == EFI_ALREADY_STARTED) {
        // Return 'Success' if Already Started
        Status = EFI_SUCCESS;
    }

    return Status;
} // static EFI_STATUS EFIAPI gRTSetVariableEx()

static
VOID FlagKernelActive (VOID) {
    // DA-TAG: Flag that the kernel has started
    //         To disable BootServices access
    if (gKernelStarted) return;

    gKernelStarted = TRUE;
} // static VOID FlagKernelActive()

static
VOID EFIAPI HandleExitBootServicesEvent (
    IN EFI_EVENT   Event,
    IN VOID       *Context
) {
    FlagKernelActive();
} // static VOID EFIAPI HandleExitBootServicesEvent()

static
VOID EFIAPI HandleVirtualAddressChangeEvent (
    IN EFI_EVENT   Event,
    IN VOID       *Context
) {
    gRT->ConvertPointer (
        EFI_OPTIONAL_PTR,
        (VOID **) &OrigSetVariableRT
    );
    FlagKernelActive();
} // static VOID EFIAPI HandleVirtualAddressChangeEvent()

static
VOID SetNvramGuard (
    IN EFI_SYSTEM_TABLE *SystemTable,
    IN BOOLEAN           Activate
) {
    EFI_STATUS        Status;
    static BOOLEAN    ProtectActive         = FALSE;
    static EFI_EVENT  OurBootServicesEvent  =  NULL;
    static EFI_EVENT  OurAddressChangeEvent =  NULL;

    if (!GlobalConfig.NvramProtect) {
        // Early Return
        return;
    }

    if (Activate) {
        if (!ProtectActive) {
            ProtectActive    =             TRUE;
            gRT->SetVariable = gRTSetVariableEx;
            gRT->Hdr.CRC32   =                0;
            REFIT_CALL_3_WRAPPER(
                gBS->CalculateCrc32, gRT,
                gRT->Hdr.HeaderSize, &gRT->Hdr.CRC32
            );

            Status = (
                OurBootServicesEvent != NULL
            ) ? REFIT_CALL_1_WRAPPER(
                    gBS->CheckEvent,
                    OurBootServicesEvent
            ) : EFI_NOT_FOUND;
            if (EFI_ERROR(Status)) {
                REFIT_CALL_5_WRAPPER(
                    gBS->CreateEvent, EVT_SIGNAL_EXIT_BOOT_SERVICES,
                    TPL_CALLBACK, HandleExitBootServicesEvent,
                    NULL, &OurBootServicesEvent
                );
            }

            Status = (
                OurAddressChangeEvent != NULL
            ) ? REFIT_CALL_1_WRAPPER(
                    gBS->CheckEvent,
                    OurAddressChangeEvent
            ) : EFI_NOT_FOUND;
            if (EFI_ERROR(Status)) {
                REFIT_CALL_5_WRAPPER(
                    gBS->CreateEvent, EVT_SIGNAL_VIRTUAL_ADDRESS_CHANGE,
                    TPL_CALLBACK, HandleVirtualAddressChangeEvent,
                    NULL, &OurAddressChangeEvent
                );
            }
        }
    }
    else {
        if (ProtectActive) {
            ProtectActive    =             FALSE;
            gRT->SetVariable = OrigSetVariableRT;
            gRT->Hdr.CRC32   =                 0;
            REFIT_CALL_3_WRAPPER(
                gBS->CalculateCrc32, gRT,
                gRT->Hdr.HeaderSize, &gRT->Hdr.CRC32
            );

            Status = (
                OurBootServicesEvent != NULL
            ) ? REFIT_CALL_1_WRAPPER(
                    gBS->CheckEvent,
                    OurBootServicesEvent
            ) : EFI_NOT_FOUND;
            if (!EFI_ERROR(Status)) {
                REFIT_CALL_1_WRAPPER(
                    gBS->CloseEvent,
                    OurBootServicesEvent
                );
            }

            Status = (
                OurAddressChangeEvent != NULL
            ) ? REFIT_CALL_1_WRAPPER(
                    gBS->CheckEvent,
                    OurAddressChangeEvent
            ) : EFI_NOT_FOUND;
            if (!EFI_ERROR(Status)) {
                REFIT_CALL_1_WRAPPER(
                    gBS->CloseEvent,
                    OurAddressChangeEvent
                );
            }
        }
    }
} // static VOID SetNvramGuard()

static
EFI_STATUS FilterCSR (VOID) {
    EFI_STATUS Status;


    Status = (
        !GlobalConfig.NormaliseCSR
    ) ? EFI_NOT_STARTED : NormaliseCSR();

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_THREE_STAR_MID, L"Normalise CSR ... %r", Status);
    LOG_MSG("%s    * Status:- '%r ... Normalise CSR'", OffsetNext, Status);
    #endif

    return Status;
} // static EFI_STATUS FilterCSR()

static
BOOLEAN CheckToggledCSR (VOID) {
    BOOLEAN Active;
    BOOLEAN Retval;


    Active = (
        MyStrStr (gCsrStatus, L"Enabled")
    ) ? FALSE : TRUE;

    Retval = TRUE;
    if (GlobalConfig.DynamicCSR == -1) {
        // Configured to Always Disable SIP/SSV
        if (!Active) {
            // Disable SIP/SSV as currently enabled
            Retval = FALSE;
        }
    }
    else {
        if (GlobalConfig.DynamicCSR == 1) {
            // Configured to Always Enable SIP/SSV
            if (Active) {
                // Enable SIP/SSV as currently disbled
                Retval = FALSE;
            }
        }
    }

    return Retval;
} // static BOOLEAN CheckToggledCSR()

static
VOID AlignCSR (VOID) {
    #if REFIT_DEBUG > 0
    CHAR16         *TmpStr;
    CHAR16         *MsgStr;
    #endif

    EFI_STATUS      Status;
    UINT32          CsrStatus;
    BOOLEAN         HandledCSR;
    BOOLEAN         RotatedCSR;

    static BOOLEAN  RunOnce = FALSE;


    if (RunOnce || GlobalConfig.CsrValues == NULL) {
        // Set for early exit ... already run once or CsrValues not configured
        GlobalConfig.DynamicCSR = 0;
    }
    RunOnce = TRUE;

    if (GlobalConfig.DynamicCSR == 0) {
        // Early Exit ... Set to not align CSR
        return;
    }

    #if REFIT_DEBUG > 0
    MsgStr = StrDuplicate (
        L"E N F O R C E   C S R   P O L I C Y"
    );
    ALT_LOG(1, LOG_LINE_SEPARATOR, L"%s", MsgStr);
    LOG_MSG("%s", MsgStr);
    MY_FREE_POOL(MsgStr);

    ALT_LOG(1, LOG_LINE_NORMAL, L"Vet and Set SIP/SSV");
    #endif

    do {
        RotatedCSR = HandledCSR = FALSE;

        if (!HasMacOS) {
            #if REFIT_DEBUG > 0
            Status = EFI_NOT_STARTED;
            #endif

            // Abort ... No Mac OS Instance
            break;
        }

        if (GlobalConfig.DynamicCSR !=  1 &&
            GlobalConfig.DynamicCSR != -1
        ) {
            #if REFIT_DEBUG > 0
            Status = EFI_INVALID_PARAMETER;
            #endif

            // Abort ... Improperly configured
            break;
        }

        // Try to get and record current CSR status
        Status = GetCsrStatus (&CsrStatus);
        if (EFI_ERROR(Status)) {
            // Abort ... Invalid CSR Status
            break;
        }
        RecordgCsrStatus (CsrStatus, FALSE);
        HandledCSR = TRUE;

        // Check whether CSR should be rotated
        RotatedCSR = CheckToggledCSR();
        if (RotatedCSR) {
            #if REFIT_DEBUG > 0
            Status = EFI_ALREADY_STARTED;
            #endif

            // Break Early ... Do *NOT* Rotate
            break;
        }

        // Rotate SIP/SSV from current setting
        RotateCsrValue (FALSE);
        RotatedCSR = CheckToggledCSR();

        if (!RotatedCSR) {
            // Try again if not set
            // Some may have more than one value
            RotateCsrValue (FALSE);
            RotatedCSR = CheckToggledCSR();

            if (!RotatedCSR) {
                // Try a third and final time if not set
                RotateCsrValue (FALSE);
                RotatedCSR = CheckToggledCSR();
            }
        }
    } while (0); // This 'loop' only runs once

    if (!RotatedCSR || !HandledCSR) {
        GlobalConfig.DynamicCSR = 0;
    }

    #if REFIT_DEBUG > 0
    if (RotatedCSR && HandledCSR) {
        TmpStr = (
            GlobalConfig.DynamicCSR == 1
        ) ? L"Enable" : L"Disable";
    }
    else if (!HandledCSR) {
        // Aborted
        TmpStr = L"Adjust";
    }
    else {
        // Failed to Definitively Rotate CSR
        // That is, !RotatedCSR
        Status = EFI_NOT_READY;
        TmpStr = L"Could *NOT* Definitively Set";
    }

    MsgStr = PoolPrint (
        L"%s SIP/SSV ... %r",
        TmpStr, Status
    );
    ALT_LOG(1, LOG_STAR_HEAD_SEP, L"%s", MsgStr);
    ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
    LOG_MSG("\n");
    LOG_MSG("INFO: %s", MsgStr);
    LOG_MSG("\n\n");
    MY_FREE_POOL(MsgStr);
    #endif
} // static VOID AlignCSR()

#if REFIT_DEBUG > 0
static
VOID LogDisableCheck (
    IN CHAR16     *TypStr,
    IN EFI_STATUS  Result
) {
    CHAR16 *MsgStr;


    MsgStr = PoolPrint (
        L"Status:- '%r ... %s'",
        Result, TypStr
    );
    ALT_LOG(1, LOG_THREE_STAR_MID, L"%s", MsgStr);
    LOG_MSG("%s    * %s", OffsetNext, MsgStr);
    MY_FREE_POOL(MsgStr);
} // static VOID LogDisableCheck()
#endif

static
VOID HandleArgs (
    IN EFI_STATUS  Result
) {
    #if REFIT_DEBUG > 0
    if (VarNoCheckAMFI    ) LogDisableCheck (BOOT_FIX_STR_01, Result);
    if (VarNoCheckCompat  ) LogDisableCheck (BOOT_FIX_STR_02, Result);
    if (VarDisablePanicLog) LogDisableCheck (BOOT_FIX_STR_03, Result);
    #endif

    VarNoCheckAMFI     = FALSE;
    VarNoCheckCompat   = FALSE;
    VarDisablePanicLog = FALSE;
} // static VOID HandleArgs()

static
EFI_STATUS StoreArgs (
    IN CHAR16       *BootArg
) {
    CHAR8           *DataNVram;


    DataNVram = AllocatePool (
        (StrLen (BootArg) + 1) * sizeof (CHAR8)
    );
    if (DataNVram == NULL) {
        return EFI_OUT_OF_RESOURCES;
    }

    // Convert Unicode String 'BootArg' to Ascii String 'DataNVram'
    UnicodeStrToAsciiStr (
        BootArg,
        DataNVram
    );

    return StoreBootArgsNvram (DataNVram);
} // static EFI_STATUS StoreArgs()

static
VOID SetBootArgs (VOID) {
    #if REFIT_DEBUG > 0
    CHAR16       *MsgStr;
    BOOLEAN       LogDisableCheckAMFI;
    BOOLEAN       LogDisableCheckCompat;
    BOOLEAN       LogDisableNvramPanicLog;
    #endif

    EFI_STATUS    Status;
    CHAR16       *BootArg;
    CHAR8        *DataNVram;
    VOID         *VarData;


    if (GlobalConfig.SetBootArgs == NULL ||
        GlobalConfig.SetBootArgs[0] == L'\0'
    ) {
        #if REFIT_DEBUG > 0
        Status = EFI_INVALID_PARAMETER;

        MsgStr = PoolPrint (
            L"Reset Boot Args ... %r",
            Status
        );
        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
        LOG_MSG("%s    * %s", OffsetNext, MsgStr);
        MY_FREE_POOL(MsgStr);
        #endif

        // Early Return
        return;
    }

    if (MyStrStr (GlobalConfig.SetBootArgs, L"nvram_paniclog")) {
        // Do not duplicate 'nvram_paniclog=0'
        VarDisablePanicLog = FALSE;
#if REFIT_DEBUG > 0
        LogDisableNvramPanicLog = GlobalConfig.DisableNvramPanicLog;
    }
    else {
        LogDisableNvramPanicLog = FALSE;
#endif
    }

    if (MyStrStr (GlobalConfig.SetBootArgs, L"amfi_get_out_of_my_way")) {
        // Do not duplicate 'amfi_get_out_of_my_way=1'
        VarNoCheckAMFI = FALSE;
#if REFIT_DEBUG > 0
        LogDisableCheckAMFI = GlobalConfig.DisableCheckAMFI;
    }
    else {
        LogDisableCheckAMFI = FALSE;
#endif
    }

    if (MyStrStr (GlobalConfig.SetBootArgs, L"-no_compat_check")) {
        // Do not duplicate '-no_compat_check'
        VarNoCheckCompat = FALSE;
#if REFIT_DEBUG > 0
        LogDisableCheckCompat = GlobalConfig.DisableCheckCompat;
    }
    else {
        LogDisableCheckCompat = FALSE;
#endif
    }

    if (GlobalConfig.DisableCheckAMFI   &&
        GlobalConfig.DisableCheckCompat &&
        GlobalConfig.DisableNvramPanicLog
    ) {
        // Combine with DisableNvramPanicLog, DisableCheckAMFI and DisableCheckCompat
        BootArg = PoolPrint (
            L"%s nvram_paniclog=0 amfi_get_out_of_my_way=1 -no_compat_check",
            GlobalConfig.SetBootArgs
        );
    }
    else if (
        GlobalConfig.DisableCheckAMFI &&
        GlobalConfig.DisableNvramPanicLog
    ) {
        // Combine with DisableNvramPanicLog and DisableCheckAMFI
        BootArg = PoolPrint (
            L"%s nvram_paniclog=0 amfi_get_out_of_my_way=1",
            GlobalConfig.SetBootArgs
        );
    }
    else if (
        GlobalConfig.DisableCheckCompat &&
        GlobalConfig.DisableNvramPanicLog
    ) {
        // Combine with DisableNvramPanicLog and DisableCheckCompat
        BootArg = PoolPrint (
            L"%s nvram_paniclog=0 -no_compat_check",
            GlobalConfig.SetBootArgs
        );
    }
    else if (
        GlobalConfig.DisableCheckAMFI &&
        GlobalConfig.DisableCheckCompat
    ) {
        // Combine with DisableCheckAMFI and DisableCheckCompat
        BootArg = PoolPrint (
            L"%s amfi_get_out_of_my_way=1 -no_compat_check",
            GlobalConfig.SetBootArgs
        );
    }
    else if (GlobalConfig.DisableNvramPanicLog) {
        // Combine with DisableNvramPanicLog
        BootArg = PoolPrint (
            L"%s nvram_paniclog=0",
            GlobalConfig.SetBootArgs
        );
    }
    else if (GlobalConfig.DisableCheckAMFI) {
        // Combine with DisableCheckAMFI
        BootArg = PoolPrint (
            L"%s amfi_get_out_of_my_way=1",
            GlobalConfig.SetBootArgs
        );
    }
    else if (GlobalConfig.DisableCheckCompat) {
        // Combine with DisableCheckCompat
        BootArg = PoolPrint (
            L"%s -no_compat_check",
            GlobalConfig.SetBootArgs
        );
    }
    else {
        // Use alone
        BootArg = StrDuplicate (
            GlobalConfig.SetBootArgs
        );
    }

    VarData = NULL;
    DataNVram = AllocatePool (
        sizeof (CHAR8) * (StrLen (BootArg) + 1)
    );
    Status = (
        DataNVram != NULL
    ) ? EFI_SUCCESS : EFI_OUT_OF_RESOURCES;
    if (!EFI_ERROR(Status)) {
        /* coverity[check_return: SUPPRESS] */
        GetHardwareNvramVariable (
            L"boot-args",
            &AppleBootGuid,
            &VarData, NULL
        );

        if (VarData && MyStrStr (VarData, BootArg)) {
            Status = EFI_ALREADY_STARTED;
        }
        else {
            // Convert Unicode String 'BootArg' to Ascii String 'DataNVram'
            UnicodeStrToAsciiStr (
                BootArg, DataNVram
            );
            Status = StoreBootArgsNvram (DataNVram);
        }
    }

    #if REFIT_DEBUG > 0
    if (LogDisableCheckAMFI    ) LogDisableCheck (BOOT_FIX_STR_01, Status);
    if (LogDisableCheckCompat  ) LogDisableCheck (BOOT_FIX_STR_02, Status);
    if (LogDisableNvramPanicLog) LogDisableCheck (BOOT_FIX_STR_03, Status);

    MsgStr = PoolPrint (
        L"Status:- '%r ... Set Boot Arguments: %s'",
        Status, GlobalConfig.SetBootArgs
    );
    ALT_LOG(1, LOG_THREE_STAR_MID, L"%s", MsgStr);
    LOG_MSG("%s    * %s", OffsetNext, MsgStr);
    MY_FREE_POOL(MsgStr);
    #endif

    MY_FREE_POOL(VarData);
    MY_FREE_POOL(BootArg);
    MY_FREE_POOL(DataNVram);
} // static VOID SetBootArgs()

static
EFI_STATUS NoCheckAMFI (VOID) {
    EFI_STATUS    Status;
    CHAR16       *BootArg;
    CHAR16       *CurArgs;
    CHAR16       *ArgData;
    VOID         *VarData;


    if (!VarNoCheckAMFI) {
        // Early Return ... Do Not Log
        return EFI_NOT_STARTED;
    }

    VarData = NULL;
    BootArg = NULL;
    ArgData = L"amfi_get_out_of_my_way";
    Status  = GetHardwareNvramVariable (
        L"boot-args",
        &AppleBootGuid,
        &VarData, NULL
    );
    if (EFI_ERROR(Status)) {
        if (Status == EFI_NOT_FOUND) {
            Status  = EFI_SUCCESS;
            BootArg = PoolPrint (L"%s=1", ArgData);
        }
    }
    else {
        CurArgs = MyAsciiStrCopyToUnicode (
            (CHAR8 *) VarData, 0
        );
        if (FindSubStr (CurArgs, ArgData)) {
            Status = EFI_ALREADY_STARTED;
        }
        else {
            if (VarNoCheckCompat) {
                if (!FindSubStr (CurArgs, L"amfi_get_out_of_my_way")) {
                    ArgData = L"-no_compat_check amfi_get_out_of_my_way";
                }
            }

            if (VarDisablePanicLog) {
                if (!FindSubStr (CurArgs, L"nvram_paniclog")) {
                    if (VarNoCheckCompat) {
                        ArgData = L"nvram_paniclog=0 -no_compat_check amfi_get_out_of_my_way";
                    }
                    else {
                        ArgData = L"nvram_paniclog=0 amfi_get_out_of_my_way";
                    }
                }
            }

            BootArg = PoolPrint (
                L"%s %s=1",
                CurArgs, ArgData
            );
        }
        MY_FREE_POOL(CurArgs);
    }

    if (!EFI_ERROR(Status)) {
        Status = StoreArgs (BootArg);
    }
    MY_FREE_POOL(BootArg);

    if (!EFI_ERROR(Status)) {
        HandleArgs (Status);
    }
    else {
        VarNoCheckAMFI = FALSE;

        #if REFIT_DEBUG > 0
        LogDisableCheck (BOOT_FIX_STR_01, Status);
        #endif
    }

    MY_FREE_POOL(VarData);

    return Status;
} // static EFI_STATUS NoCheckAMFI()

static
EFI_STATUS NoCheckCompat (VOID) {
    EFI_STATUS    Status;
    CHAR16       *BootArg;
    CHAR16       *CurArgs;
    CHAR16       *ArgData;
    VOID         *VarData;


    if (!VarNoCheckCompat) {
        // Early Return ... Do Not Log
        return EFI_NOT_STARTED;
    }

    VarData = NULL;
    BootArg = NULL;
    ArgData = L"-no_compat_check";
    Status  = GetHardwareNvramVariable (
        L"boot-args",
        &AppleBootGuid,
        &VarData, NULL
    );
    if (EFI_ERROR(Status)) {
        if (Status == EFI_NOT_FOUND) {
            Status  = EFI_SUCCESS;
            BootArg = StrDuplicate (ArgData);
        }
    }
    else {
        CurArgs = MyAsciiStrCopyToUnicode (
            (CHAR8 *) VarData, 0
        );
        if (FindSubStr (CurArgs, ArgData)) {
            Status = EFI_ALREADY_STARTED;
        }
        else {
            if (VarNoCheckAMFI) {
                if (!FindSubStr (CurArgs, L"amfi_get_out_of_my_way")) {
                    ArgData = L"amfi_get_out_of_my_way=1 -no_compat_check";
                }
            }

            if (VarDisablePanicLog) {
                if (!FindSubStr (CurArgs, L"nvram_paniclog")) {
                    if (VarNoCheckAMFI) {
                        ArgData = L"nvram_paniclog=0 amfi_get_out_of_my_way=1 -no_compat_check";
                    }
                    else {
                        ArgData = L"nvram_paniclog=0 -no_compat_check";
                    }
                }
            }

            BootArg = PoolPrint (
                L"%s %s",
                CurArgs, ArgData
            );
        }
        MY_FREE_POOL(CurArgs);
    }

    if (!EFI_ERROR(Status)) {
        Status = StoreArgs (BootArg);
    }
    MY_FREE_POOL(BootArg);

    if (!EFI_ERROR(Status)) {
        HandleArgs (Status);
    }
    else {
        VarNoCheckCompat = FALSE;

        #if REFIT_DEBUG > 0
        LogDisableCheck (BOOT_FIX_STR_02, Status);
        #endif
    }

    MY_FREE_POOL(VarData);

    return Status;
} // static EFI_STATUS NoCheckCompat()

static
EFI_STATUS NoNvramPanicLog (VOID) {
    EFI_STATUS    Status;
    CHAR16       *BootArg;
    CHAR16       *CurArgs;
    CHAR16       *ArgData;
    VOID         *VarData;


    if (!VarDisablePanicLog ) {
        // Early Return ... Do Not Log
        return EFI_NOT_STARTED;
    }

    VarData = NULL;
    BootArg = NULL;
    ArgData = L"nvram_paniclog";
    Status  = GetHardwareNvramVariable (
        L"boot-args",
        &AppleBootGuid,
        &VarData, NULL
    );
    if (EFI_ERROR(Status)) {
        if (Status == EFI_NOT_FOUND) {
            Status  = EFI_SUCCESS;
            BootArg = PoolPrint (L"%s=0", ArgData);
        }
    }
    else {
        CurArgs = MyAsciiStrCopyToUnicode (
            (CHAR8 *) VarData, 0
        );
        if (FindSubStr (CurArgs, ArgData)) {
            Status = EFI_ALREADY_STARTED;
        }
        else {
            if (VarNoCheckAMFI) {
                if (!FindSubStr (CurArgs, L"amfi_get_out_of_my_way")) {
                    ArgData = L"amfi_get_out_of_my_way=1 nvram_paniclog";
                }
            }

            if (VarNoCheckCompat) {
                if (!FindSubStr (CurArgs, L"-no_compat_check")) {
                    if (VarNoCheckAMFI) {
                        ArgData = L"-no_compat_check amfi_get_out_of_my_way=1 nvram_paniclog";
                    }
                    else {
                        ArgData = L"-no_compat_check nvram_paniclog";
                    }
                }
            }

            BootArg = PoolPrint (
                L"%s %s=0",
                CurArgs, ArgData
            );
        }
        MY_FREE_POOL(CurArgs);
    }

    if (!EFI_ERROR(Status)) {
        Status = StoreArgs (BootArg);
    }
    MY_FREE_POOL(BootArg);

    if (!EFI_ERROR(Status)) {
        HandleArgs (Status);
    }
    else {
        VarDisablePanicLog = FALSE;

        #if REFIT_DEBUG > 0
        LogDisableCheck (BOOT_FIX_STR_03, Status);
        #endif
    }

    MY_FREE_POOL(VarData);

    return Status;
} // static EFI_STATUS NoNvramPanicLog()

static
EFI_STATUS TrimCoerce (VOID) {
    #if REFIT_DEBUG > 0
    CHAR16       *MsgStr;
    #endif

    EFI_STATUS    Status;
    CHAR8         DataNVram[1] = {0x01};


    if (!GlobalConfig.ForceTRIM) {
        // Early Return
        return EFI_NOT_STARTED;
    }

    Status = SetHardwareNvramVariable (
        L"EnableTRIM",
        &AppleBootGuid,
        AccessFlagsFull,
        AsciiStrSize (DataNVram), DataNVram
    );

    #if REFIT_DEBUG > 0
    MsgStr = PoolPrint (
        L"Forcefully Enable TRIM ... %r",
        Status
    );
    ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
    LOG_MSG("%s    * %s", OffsetNext, MsgStr);
    MY_FREE_POOL(MsgStr);
    #endif

    return Status;
} // static EFI_STATUS TrimCoerce()

// Extended 'OpenProtocol'
// Ensures Interface for Boot Loading Screen
static
EFI_STATUS EFIAPI OpenProtocolEx (
    IN   EFI_HANDLE    Handle,
    IN   EFI_GUID     *Protocol,
    OUT  VOID        **Interface OPTIONAL,
    IN   EFI_HANDLE    AgentHandle,
    IN   EFI_HANDLE    ControllerHandle,
    IN   UINT32        Attributes
) {
    EFI_STATUS  Status;


    Status = REFIT_CALL_6_WRAPPER(
        OrigOpenProtocolBS, Handle,
        Protocol, Interface,
        AgentHandle, ControllerHandle, Attributes
    );
    if (!EFI_ERROR(Status)) {
        if (CompareGuid (&gEfiGraphicsOutputProtocolGuid, Protocol)) {
            Status = REFIT_CALL_3_WRAPPER(
                gBS->LocateProtocol, &gEfiGraphicsOutputProtocolGuid,
                NULL, Interface
            );
        }
        else {
            if (CompareGuid (&gEfiUgaDrawProtocolGuid, Protocol)) {
                Status = REFIT_CALL_3_WRAPPER(
                    gBS->LocateProtocol, &gEfiUgaDrawProtocolGuid,
                    NULL, Interface
                );
            }
        }
    }

    return Status;
} // EFI_STATUS EFIAPI OpenProtocolEx()


// Extended 'HandleProtocol'
// Routes 'HandleProtocol' to 'OpenProtocol'
static
EFI_STATUS EFIAPI HandleProtocolEx (
    IN   EFI_HANDLE   Handle,
    IN   EFI_GUID    *Protocol,
    OUT  VOID       **Interface
) {
    EFI_STATUS        Status;


    Status = REFIT_CALL_6_WRAPPER(
        gBS->OpenProtocol, Handle,
        Protocol, Interface,
        gImageHandle, NULL, EFI_OPEN_PROTOCOL_BY_HANDLE_PROTOCOL
    );

    return Status;
} // EFI_STATUS HandleProtocolEx()

static
VOID RemapOpenProtocol (VOID) {
    if (GOPDraw == NULL &&
        UGADraw == NULL
    ) {
        // GOP and UGA Absent
        // Early Return
        return;
    }

    if (AppleFirmware &&
        (
            !DevicePresence   ||
            AppleFramebuffers == 0
        )
    ) {
        // Compact Mac or Mac without AppleFramebuffers
        // Early Return
        return;
    }

    // Amend EFI_BOOT_SERVICES.OpenProtocol
    gBS->OpenProtocol = OpenProtocolEx;
    gBS->Hdr.CRC32    = 0;
    REFIT_CALL_3_WRAPPER(
        gBS->CalculateCrc32, gBS,
        gBS->Hdr.HeaderSize, &gBS->Hdr.CRC32
    );
} // static VOID RemapOpenProtocol()

static
UINTN RunTrustSync (
    LOADER_ENTRY              *Entry
) {
    #if REFIT_DEBUG > 0
    CHAR16                    *MsgStr;
    BOOLEAN                    CheckMute = FALSE;
    #endif

    EFI_STATUS                 Status;
    CHAR16                    *VarName;
    UINTN                      BootNum;
    UINTN                      EntrySize;
    UINTN                      ExitChain;
    BOOLEAN                    LoaderValid;
    BOOLEAN                    AlreadyExists;
    EFI_DEVICE_PATH_PROTOCOL  *DevicePath;


    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_NORMAL, L"%s", Entry->me.Title);

    MY_MUTELOGGER_SET;
    #endif
    LoaderValid = IsValidLoader (
        Entry->Volume->RootDir,
        Entry->LoaderPath
    );
    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;
    #endif

    if (!LoaderValid) {
        #if REFIT_DEBUG > 0
        MsgStr = StrDuplicate (L"ERROR: Invalid Binary!!");
        ALT_LOG(1, LOG_STAR_SEPARATOR, L"%s", MsgStr);
        LOG_MSG("%s    * %s", OffsetNext, MsgStr);
        LOG_MSG("%s", OffsetNext);
        MY_FREE_POOL(MsgStr);
        #endif

        // Invalid Binary ... Early Return
        return SYNC_TRUST_HALT;
    }

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
    ALT_LOG(1, LOG_LINE_NORMAL, L"Config Setting Detected:- 'sync_trust'");
    #endif

    if (GlobalConfig.SyncTrust & REQUIRE_TRUST_VERIFY) {
        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_LINE_THIN_SEP, L"Prepare Menu Screen");
        ALT_LOG(1, LOG_LINE_NORMAL, L"Screen Title:- '%s'", TRUSTED_BOOT_CONFIRM);
        #endif

        ExitChain = AbortSyncTrust();
        if (ExitChain != SYNC_TRUST_BOOT) {
            // Early Return
            return ExitChain;
        }

        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        #endif
    }

    // Construct Boot Entry
    Status = ConstructBootEntry (
        Entry->Volume->DeviceHandle,
        Entry->LoaderPath, Entry->Volume->VolName,
        (CHAR8**) &DevicePath,
        &EntrySize
    );
    if (EFI_ERROR(Status)) {
        // Boot Entry Error ... Early Return
        return SYNC_TRUST_HALT;
    }

    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_SET;
    #endif

    AlreadyExists = FALSE;
    BootNum = FindBootNum (
        DevicePath,
        EntrySize,
        &AlreadyExists
    );
    VarName = PoolPrint (L"Boot%04x", BootNum);

    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;

    ALT_LOG(1, LOG_LINE_NORMAL, L"Select Boot#### Variable:- '%s'", VarName);
    #endif

    if (!AlreadyExists) {
        Status = EfivarSetRaw (
           &GlobalGuid, VarName,
           DevicePath, EntrySize, TRUE
        );

        // Wait 0.50 second
        // DA-TAG: 100 Loops == 1 Sec
        RefitStall (50);

        if (EFI_ERROR(Status)) {
            MY_FREE_POOL(VarName);
            MY_FREE_POOL(DevicePath);

            // BootEntry Build Failure ... Early Return
            return SYNC_TRUST_HALT;
        }
    }

    Status = EfivarSetRaw (
       &GlobalGuid, L"BootNext",
       &BootNum, sizeof (UINT16), TRUE
    );

    // Wait 0.50 second
    // DA-TAG: 100 Loops == 1 Sec
    RefitStall (50);

    MY_FREE_POOL(VarName);
    MY_FREE_POOL(DevicePath);

    if (EFI_ERROR(Status)) {
        // BootEntry Build Failure ... Early Return
        return SYNC_TRUST_HALT;
    }

    #if REFIT_DEBUG > 0
    MsgStr = StrDuplicate (L"Status:- 'Success ... Native Boot Chain Setup'");
    ALT_LOG(1, LOG_THREE_STAR_MID, L"%s", MsgStr);
    LOG_MSG("%s    * %s", OffsetNext, MsgStr);
    LOG_MSG("%s", OffsetNext);
    MY_FREE_POOL(MsgStr);
    #endif

    egDisplayMessage (
        L"Restart in Native Boot Chain", &BGColorBase,
        CENTER, 2, L"PauseSeconds"
    );

    #if REFIT_DEBUG > 0
    MsgStr = StrDuplicate (L"Restart in Native Boot Chain for Loader");
    LOG_MSG("\n");
    LOG_MSG("%s File", MsgStr);
    ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
    ALT_LOG(1, LOG_LINE_NORMAL, L"%s:- '%s'", MsgStr, Entry->LoaderPath);
    MY_FREE_POOL(MsgStr);
    #endif

    StoreLoaderName (Entry->me.Title);

    #if REFIT_DEBUG > 0
    OUT_TAG();
    #endif

    // Reboot into new BootNext entry
    REFIT_CALL_4_WRAPPER(
        gRT->ResetSystem, EfiResetCold,
        EFI_SUCCESS, 0, NULL
    );

    #if REFIT_DEBUG > 0
    UnexpectedReturn (L"Trusted Boot Chain Reset");
    #endif

    return SYNC_TRUST_HALT;
} // static UINTN RunTrustSync()

static
VOID RunNVramSync (
    CHAR16       *SelectionName,
    BOOLEAN       IsMacOS
) {
    #if REFIT_DEBUG > 0
    CHAR16       *MsgStr;
    BOOLEAN       CheckMute = FALSE;
    #endif

    EFI_STATUS    Status;
    BOOLEAN       Proceed;
    UINT8        *TmpBuffer;
    CHAR16       *PreviousBoot;


    if (GlobalConfig.SyncNVram < 1) {
        // Sync Off ... Early Return
        return;
    }

    Proceed = TRUE;

    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_SET;
    #endif

    Status = EfivarGetRaw (
        &AppleBootGuid, L"bluetoothInternalControllerinfo",
        (VOID **) &TmpBuffer, NULL
    );
    if (Status == EFI_NOT_FOUND) {
        Status = EfivarGetRaw (
            &AppleBootGuid, L"bluetoothActiveControllerInfo",
            (VOID **) &TmpBuffer, NULL
        );
        if (Status == EFI_NOT_FOUND) {
            Status = EfivarGetRaw (
                &AppleBootGuid, L"bluetoothExternalDongleFailed",
                (VOID **) &TmpBuffer, NULL
            );
            if (Status == EFI_NOT_FOUND) {
                // Not Present
                Proceed = FALSE;
            }
        }
    }

    if (Proceed                      &&
        !GlobalConfig.TransientBoot  &&
        (GlobalConfig.SyncNVram == 1 || GlobalConfig.SyncNVram == 2)
    ) {
        Status = EfivarGetRaw (
            &RefindPlusGuid, L"PreviousBoot",
            (VOID **) &PreviousBoot, NULL
        );
        if (!EFI_ERROR(Status)) {
            if (MyStriCmp (PreviousBoot, SelectionName)) {
                // Matched Previous
                Proceed = FALSE;
            }
            else {
                if (IsMacOS &&
                    MyStrBegins (L"Load Instance: Mac OS", PreviousBoot)
                ) {
                    // Sucessive Mac OS Boots
                    Proceed = FALSE;
                }
            }
        }
    }

    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;
    #endif

    if (Proceed &&
        (GlobalConfig.SyncNVram == 2 || GlobalConfig.SyncNVram == 3)
    ) {
        // Confirm Sync
        Proceed = ConfirmSyncNVram();
    }

    if (!Proceed) {
        // Early Return
        return;
    }

    SetHardwareNvramVariable (
        L"bluetoothInternalControllerinfo",
        &AppleBootGuid,
        AccessFlagsBoot, 0, NULL
    );
    SetHardwareNvramVariable (
        L"bluetoothActiveControllerInfo",
        &AppleBootGuid,
        AccessFlagsBoot, 0, NULL
    );
    SetHardwareNvramVariable (
        L"bluetoothExternalDongleFailed",
        &AppleBootGuid,
        AccessFlagsBoot, 0, NULL
    );

    #if REFIT_DEBUG > 0
    MsgStr = L"Status:- 'Success ... Apply nvRAM Sync'";
    ALT_LOG(1, LOG_THREE_STAR_MID, L"%s", MsgStr);
    LOG_MSG("%s    * %s", OffsetNext, MsgStr);
    #endif
} // static VOID RunNVramSync()

static
VOID RunMacBootSupportFuncs (
    CHAR16       *SelectionName
) {
    // Set Mac boot args if configured to
    // Disables AMFI if DisableCheckAMFI is active
    // Disables Mac OS compatibility check if DisableCheckCompat is active
    // Disables Mac OS kernel panic logging to nvRAM if DisableNvramPanicLog is active
    if (GlobalConfig.SetBootArgs != NULL &&
        GlobalConfig.SetBootArgs[0] != L'\0'
    ) {
        SetBootArgs();
    }

    // Filter out the 'APPLE_INTERNAL' CSR bit if required
    FilterCSR();

    // Disable AMFI if configured to and not previously disabled
    NoCheckAMFI();

    // Disable Mac OS compatibility check if configured to and not previously disabled
    NoCheckCompat();

    // Disable Mac OS kernel panic logging to nvRAM if configured to and not previously disabled
    NoNvramPanicLog();

    // Enable TRIM on non-Apple SSDs if configured to
    TrimCoerce();

    // Sync nvRAM
    RunNVramSync (SelectionName, TRUE);

    // Re-Map OpenProtocol
    RemapOpenProtocol();
} // static VOID RunMacBootSupportFuncs()

static
CHAR16 * GetMacVersion (
    IN  REFIT_FILE   *File
) {
    UINTN             i;          // To stop runaway loops
    CHAR16           *Line;
    CHAR16           *TypeMacOS;
    BOOLEAN           CheckNext;
    BOOLEAN           BreakLoop;


    TypeMacOS = LABEL_UNKNOWN;
    CheckNext =         FALSE;
    BreakLoop =         FALSE;

    for (i = 0; i < 100; i++) {
        Line = ReadLine (File);
        if (Line == NULL) {
            break;
        }

        if (!CheckNext) {
            if (MyStrStr (Line, L"<key>ProductVersion") ||
                MyStrStr (Line, L"<key>ProductUserVisibleVersion")
            ) {
                CheckNext = TRUE;
            }
        }
        else {
            CheckNext = FALSE;

            if (0);
            else if (MyStrStr (Line, L"10.4."   )) TypeMacOS = L"10.04 Tiger"        ;
            else if (MyStrStr (Line, L"10.5."   )) TypeMacOS = L"10.05 Leopard"      ;
            else if (MyStrStr (Line, L"10.6."   )) TypeMacOS = L"10.06 Snow Leopard" ;
            else if (MyStrStr (Line, L"10.7."   )) TypeMacOS = L"10.07 Lion"         ;
            else if (MyStrStr (Line, L"10.8."   )) TypeMacOS = L"10.08 Mountain Lion";
            else if (MyStrStr (Line, L"10.9."   )) TypeMacOS = L"10.09 Mavericks"    ;
            else if (MyStrStr (Line, L"10.10."  )) TypeMacOS = L"10.10 Yosemite"     ;
            else if (MyStrStr (Line, L"10.11."  )) TypeMacOS = L"10.11 El Capitan"   ;
            else if (MyStrStr (Line, L"10.12."  )) TypeMacOS = L"10.12 Sierra"       ;
            else if (MyStrStr (Line, L"10.13."  )) TypeMacOS = L"10.13 High Sierra"  ;
            else if (MyStrStr (Line, L"10.14."  )) TypeMacOS = L"10.14 Mojave"       ;
            else if (MyStrStr (Line, L"<string>")) CheckNext = TRUE                  ;

            if (!CheckNext) {
                BreakLoop = TRUE;
            }
        }

        MY_FREE_POOL(Line);

        if (BreakLoop) break;
    } // for

    return TypeMacOS;
} // static CHAR16 * GetMacVersion()

static
BOOLEAN HandleExitShowInfo (VOID) {
    #if REFIT_DEBUG > 0
    const CHAR16 *AbortedMenu = L"Aborted ... ToolInfoMenu:- 'NULL'";


    ALT_LOG(1, LOG_LINE_NORMAL, L"%s", AbortedMenu);
    LOG_MSG("INFO: %s", AbortedMenu);
    LOG_MSG("\n\n");
    #endif

    return FALSE;
} // static BOOLEAN HandleExitShowInfo()

static
REFIT_MENU_SCREEN * InitToolMenu (
    CHAR16            *ToolPurpose,
    CHAR16            *Title,
    UINTN              BuiltinIconID
) {
    REFIT_MENU_SCREEN *Menu;


    Menu = AllocateZeroPool (
        sizeof (REFIT_MENU_SCREEN)
    );
    if (Menu == NULL) {
        return NULL;
    }

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_THIN_SEP, L"Prepare Menu Screen");
    ALT_LOG(1, LOG_LINE_NORMAL, L"Screen Title:- 'Prep %s Menu'", ToolPurpose);
    #endif

    Menu->TitleImage = BuiltinIcon  (BuiltinIconID          );
    Menu->Title      = PoolPrint    (L"%s Menu", Title      );
    Menu->Hint1      = StrDuplicate (SELECT_OPTION_HINT     );
    Menu->Hint2      = StrDuplicate (RETURN_MAIN_SCREEN_HINT);

    return Menu;
} // static REFIT_MENU_SCREEN * InitToolMenu()

static
VOID HandleToolMenu (
    REFIT_MENU_SCREEN **Menu,
    REFIT_MENU_ENTRY  **EntryItems,
    UINTN               EntryCount
) {
    UINTN               i;
    BOOLEAN             RetVal;


    if (EntryItems == NULL) {
        AddMenuInfoLine (*Menu, L"Could *NOT* Find Valid Instance", FALSE);
        AddMenuInfoLine (*Menu, L"  Remove from 'showtools' List",  FALSE);
        AddMenuInfoLine (*Menu, L"",                                FALSE);
    }
    else {
        for (i = 0; i < EntryCount; i++) {
            AddMenuEntry (
                *Menu, (REFIT_MENU_ENTRY *) EntryItems[i]
            );
        }
    }

    RetVal = GetMenuEntryReturn (Menu);
    if (!RetVal) {
        FreeMenuScreen (Menu);
    }
} // static VOID HandleToolMenu()

static
BOOLEAN HandleToolSelection (
    REFIT_MENU_SCREEN   *MenuScreen,
    LOADER_ENTRY       **ReturnEntryItem,
    LOADER_ENTRY      ***EntryItems
) {
    INTN                 DefaultEntry;
    UINTN                MenuExit;
    MENU_STYLE_FUNC      Style;
    REFIT_MENU_ENTRY    *ChosenOption;


    if (MenuScreen == NULL) {
        // Return 'FALSE'
        return HandleExitShowInfo();
    }

    DefaultEntry = 9999; // Use the Max Index
    Style = (
        AllowGraphicsMode
    ) ? GraphicsMenuStyle : TextMenuStyle;
    MenuExit = DrawMenuScreen (
        MenuScreen, Style,
        &DefaultEntry, &ChosenOption
    );

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_NORMAL,
        L"Returned '%d' (%s) from Menu Screen Option in '%a' Call ... %s",
        MenuExit, MenuExitInfo (MenuExit), __func__, ChosenOption->Title
    );
    LOG_MSG("\n\n");
    LOG_MSG("Received User Input:");
    LOG_MSG("%s  - %s", OffsetNext, ChosenOption->Title);
    #endif

    if (MenuExit != MENU_EXIT_ENTER ||
        ChosenOption->Tag != TAG_BASE
    ) {
        return FALSE;
    }

    *ReturnEntryItem = CopyLoaderEntry (
        (*EntryItems)[ChosenOption->Row]
    );

    return TRUE;
} // static BOOLEAN HandleToolSelection()

static
BOOLEAN ShowInfoRecoveryMac (
    CHAR16                    *ToolPurpose,
    LOADER_ENTRY             **ReturnEntryItem OPTIONAL
) {
    EFI_STATUS                 Status;
    UINTN                      i, j;
    UINTN                      TempSize;
    UINTN                      VolumeIndex;
    CHAR16                    *RecoverVol; // Do *NOT* Free
    CHAR16                    *FileName;
    REFIT_FILE                *TempFile;
    LOADER_ENTRY              *MenuEntryItem;

    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;

    #ifdef __MAKEWITH_TIANO
    BOOLEAN SkipSystemVolume;
    #endif


    do {
        if (RunOnce) break;

        ToolInfoMenu = InitToolMenu (
            ToolPurpose,
            LABEL_RECOVERY_MAC,
            BUILTIN_ICON_TOOL_APPLE_RESCUE
        );
        if (ToolInfoMenu == NULL) break;

        i = 0;
        while (1) {
            FileName = FindCommaDelimited (
                GlobalConfig.MacOSRecoveryFiles, i++
            );
            if (FileName == NULL) break;

            for (
                VolumeIndex = 0;
                VolumeIndex < RecoveryVolumesHFSCount;
                VolumeIndex++
            ) {
                if (RecoveryVolumesHFS[VolumeIndex]->RootDir != NULL &&
                    IsValidTool (RecoveryVolumesHFS[VolumeIndex], FileName)
                ) {
                    Status = RefitReadFile (
                        RecoveryVolumesHFS[VolumeIndex]->RootDir,
                        MACOS_RECOVERY_VERSION_FILE,
                        TempFile, &TempSize
                    );
                    if (EFI_ERROR(Status)) {
                        RecoverVol = L"RecoveryHD";
                    }
                    else {
                        RecoverVol = GetMacVersion (TempFile);
                        MY_FREE_FILE(TempFile);
                    }

                    MenuEntryItem = AllocateZeroPool (
                        sizeof (LOADER_ENTRY)
                    );
                    if (MenuEntryItem != NULL) {
                        MenuEntryItem->me.Title = PoolPrint (
                            L"%s - %s",
                            RECOVERY_NAME_HFS, RecoverVol
                        );
                        MenuEntryItem->me.Tag          = TAG_BASE;
                        MenuEntryItem->me.Row          = RecoveryMacEntryItemsCount;
                        MenuEntryItem->LoaderPath      = StrDuplicate (FileName);
                        MenuEntryItem->Volume          = RecoveryVolumesHFS[VolumeIndex];
                        MenuEntryItem->UseGraphicsMode = FALSE;

                        AddListElement (
                            (VOID ***) &RecoveryMacEntryItems,
                            &RecoveryMacEntryItemsCount, MenuEntryItem
                        );
                    }
                } // if (RecoveryVolumesHFS[VolumeIndex]->RootDir
            } // for VolumeIndex = 0

            MY_FREE_POOL(FileName);
        } // while {Infinite}


// DA-TAG: Limit to TianoCore
#ifdef __MAKEWITH_TIANO


        if (SingleAPFS) {
            for (i = 0; i < RecoveryVolumesAPFSCount; i++) {
                RecoverVol = NULL;

                for (j = 0; j < SystemVolumesCount; j++) {
                    SkipSystemVolume = FALSE;
                    for (
                        VolumeIndex = 0;
                        VolumeIndex < SkipApfsVolumesCount;
                        VolumeIndex++
                    ) {
                        if (GuidsAreEqual (
                            &(SkipApfsVolumes[VolumeIndex]->VolUuid),
                            &(SystemVolumes[j]->VolUuid))
                        ) {
                            SkipSystemVolume = TRUE;
                            break;
                        }
                    } // for

                    if (!SkipSystemVolume) {
                        if (GuidsAreEqual (
                            &(RecoveryVolumesAPFS[i]->PartGuid),
                            &(SystemVolumes[j]->PartGuid))
                        ) {
                            if (SystemVolumes[j]->VolRole == APFS_VOLUME_ROLE_SYSTEM ||
                                SystemVolumes[j]->VolRole == APFS_VOLUME_ROLE_UNDEFINED
                            ) {
                                RecoverVol = SystemVolumes[j]->VolName;

                                break;
                            }
                        }
                    }
                } // for j = 0

                if (RecoverVol != NULL) {
                    MenuEntryItem = AllocateZeroPool (sizeof (LOADER_ENTRY));
                    if (MenuEntryItem != NULL) {
                        MenuEntryItem->me.Title = PoolPrint (
                            L"%s - %s",
                            RECOVERY_NAME_APFS, RecoverVol
                        );
                        MenuEntryItem->me.Tag          = TAG_BASE;
                        MenuEntryItem->me.Row          = RecoveryMacEntryItemsCount;
                        MenuEntryItem->LoaderPath      = StrDuplicate (L"boot.efi");
                        MenuEntryItem->Volume          = RecoveryVolumesAPFS[i];
                        MenuEntryItem->UseGraphicsMode = FALSE;

                        AddListElement (
                            (VOID ***) &RecoveryMacEntryItems,
                            &RecoveryMacEntryItemsCount, MenuEntryItem
                        );
                    }
                }
            } // for i = 0
        } // if SingleAPFS


// DA-TAG: Limit to TianoCore
#endif

        HandleToolMenu (
            &ToolInfoMenu,
            (REFIT_MENU_ENTRY **) RecoveryMacEntryItems,
            RecoveryMacEntryItemsCount
        );
    } while (0); // This 'loop' only runs once

    RunOnce = TRUE;

    return HandleToolSelection (
        ToolInfoMenu, ReturnEntryItem,
        (LOADER_ENTRY ***) &RecoveryMacEntryItems
    );
} // static BOOLEAN ShowInfoRecoveryMac()

static
BOOLEAN ShowInfoRecoveryWin (
    CHAR16                    *ToolPurpose,
    LOADER_ENTRY             **ReturnEntryItem OPTIONAL
) {
    UINTN                      i, j;
    UINTN                      VolumeIndex;
    CHAR16                    *RecoverVol;
    CHAR16                    *FileName;
    LOADER_ENTRY              *MenuEntryItem;

    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;


    do {
        if (RunOnce) break;

        ToolInfoMenu = InitToolMenu (
            ToolPurpose,
            LABEL_RECOVERY_WIN,
            BUILTIN_ICON_TOOL_WINDOWS_RESCUE
        );
        if (ToolInfoMenu == NULL) break;

        for (i = 0; i < RecoveryWinEntryItemsCount; i++) {
            j = 0;
            while (1) {
                FileName = FindCommaDelimited (
                    GlobalConfig.WindowsRecoveryFiles, j++
                );
                if (FileName == NULL) break;

                SplitVolumeAndFilename (
                    &FileName,
                    &RecoverVol
                );

                for (
                    VolumeIndex = 0;
                    VolumeIndex < VolumesCount;
                    VolumeIndex++
                ) {
                    if (Volumes[VolumeIndex]->RootDir != NULL        &&
                        IsValidTool (Volumes[VolumeIndex], FileName) &&
                        (
                            RecoverVol == NULL ||
                            MyStriCmp (
                                RecoverVol,
                                Volumes[VolumeIndex]->VolName
                            )
                        )
                    ) {
                        MenuEntryItem = AllocateZeroPool (
                            sizeof (LOADER_ENTRY)
                        );
                        if (MenuEntryItem != NULL) {
                            MenuEntryItem->me.Title = PoolPrint (
                                L"Windows Recovery from %s via %s",
                                SetVolType (
                                    NULL,
                                    Volumes[VolumeIndex]->VolName,
                                    Volumes[VolumeIndex]->FSType
                                ),
                                FileName
                            );
                            MenuEntryItem->me.Tag          = TAG_BASE;
                            MenuEntryItem->me.Row          = RecoveryWinEntryItemsCount;
                            MenuEntryItem->LoaderPath      = StrDuplicate (FileName);
                            MenuEntryItem->Volume          = Volumes[VolumeIndex];
                            MenuEntryItem->UseGraphicsMode = FALSE;

                            AddListElement (
                                (VOID ***) &RecoveryWinEntryItems,
                                &RecoveryWinEntryItemsCount, MenuEntryItem
                            );
                        }
                    } // if Volumes[VolumeIndex]->RootDir
                } // for VolumeIndex = 0

                MY_FREE_POOL(RecoverVol);
                MY_FREE_POOL(FileName);
            } // while {Infinite}
        } // for i = 0

        HandleToolMenu (
            &ToolInfoMenu,
            (REFIT_MENU_ENTRY **) RecoveryWinEntryItems,
            RecoveryWinEntryItemsCount
        );
    } while (0); // This 'loop' only runs once

    RunOnce = TRUE;

    return HandleToolSelection (
        ToolInfoMenu, ReturnEntryItem,
        (LOADER_ENTRY ***) &RecoveryWinEntryItems
    );
} // static BOOLEAN ShowInfoRecoveryWin()

static
BOOLEAN ShowInfoMemTest (
    CHAR16                    *ToolPurpose,
    LOADER_ENTRY             **ReturnEntryItem OPTIONAL
) {
    CHAR16                    *ToolLoc;

    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;


    do {
        if (RunOnce) break;

        ToolInfoMenu = InitToolMenu (
            ToolPurpose,
            LABEL_MEMTEST,
            BUILTIN_ICON_TOOL_MEMTEST
        );
        if (ToolInfoMenu == NULL) break;

        ToolLoc = StrDuplicate (SelfDirPath);
        MergeStrings (
            &ToolLoc,
            SelfToolPath, L','
        );
        MergeUniqueItems (
            &ToolLoc,
            GlobalConfig.ToolLocations, L','
        );
        MergeUniqueItems (
            &ToolLoc,
            MEMTEST_LOCATIONS, L','
        );

        FindTool (
            ToolLoc, MEMTEST_FILES,
            ToolPurpose, BUILTIN_ICON_TOOL_MEMTEST,
            TRUE, FALSE, TAG_MEMTEST
        );
        MY_FREE_POOL(ToolLoc);

        HandleToolMenu (
            &ToolInfoMenu,
            (REFIT_MENU_ENTRY **) MemTestEntryItems,
            MemTestEntryItemsCount
        );
    } while (0); // This 'loop' only runs once

    RunOnce = TRUE;

    return HandleToolSelection (
        ToolInfoMenu, ReturnEntryItem,
        (LOADER_ENTRY ***) &MemTestEntryItems
    );
} // static BOOLEAN ShowInfoMemTest()

/**
** Dynamically scans all available file systems for UEFI shell binaries matching
** a specific naming convention within a given directory path.
*
** This function filters out directories and only aggregates files that strictly
** begin with "EFI_Shell-" and end with the ".efi" extension. The resulting
** matches are compiled into a single, comma-delimited string pool.
**
** @param[in] Path       The sub-directory path to search across all volumes
**                       (e.g., L"\\EFI\\Tools").
**
** @retval CHAR16*       A dynamically allocated, comma-separated string of
**                       found filenames. The caller is responsible for freeing
**                       the allocated memory.
** @retval NULL          Returned if Path is invalid, no file systems are found,
**                       or an internal memory allocation fails.
**/
static
CHAR16 * DynamicShellList (
    IN CHAR16                       *Path
) {
    EFI_STATUS                       Status;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *SimpleFS;
    EFI_FILE_PROTOCOL               *Root;
    EFI_FILE_PROTOCOL               *Dir;
    EFI_FILE_INFO                   *FileInfo;
    EFI_HANDLE                      *HandleBuffer;
    UINTN                            HandleCount;
    UINTN                            HandleIndex;
    UINTN                            BufferSize;
    UINTN                            ShellMin;
    UINTN                            TmpSize;
    CHAR16                          *TmpList;
    CHAR16                          *FileList;
    BOOLEAN                          BreakLoop;
    BOOLEAN                          MatchFile;

    const CHAR16                    *ShellStrEnd   = SHELL_STR_END;
    const CHAR16                    *ShellStrStart = SHELL_STR_START;


    if (Path == NULL) {
        return NULL;
    }

    // Locate Simple File System Handles
    Status = REFIT_CALL_5_WRAPPER(
        gBS->LocateHandleBuffer, ByProtocol,
        &gEfiSimpleFileSystemProtocolGuid, NULL,
        &HandleCount, &HandleBuffer
    );
    if (EFI_ERROR(Status)) {
        return NULL;
    }

    ShellMin = StrLen (
        ShellStrStart
    ) + StrLen (
        ShellStrEnd
    ) + 1;

    FileList = NULL;
    BreakLoop = FALSE;

    for (
        HandleIndex = 0;
        HandleIndex < HandleCount && !BreakLoop;
        HandleIndex++
    ) {
        Status = REFIT_CALL_3_WRAPPER(
            gBS->HandleProtocol, HandleBuffer[HandleIndex],
            &gEfiSimpleFileSystemProtocolGuid, (VOID **) &SimpleFS
        );
        if (EFI_ERROR(Status)) continue;

        Status = REFIT_CALL_2_WRAPPER(
            SimpleFS->OpenVolume,
            SimpleFS, &Root
        );
        if (EFI_ERROR(Status)) continue;

        Status = Root->Open (
            Root, &Dir, Path,
            EFI_FILE_MODE_READ, 0
        );
        if (EFI_ERROR(Status)) {
            Root->Close (Root);

            continue;
        }

        BufferSize = sizeof (CHAR16) * (
            SIZE_OF_EFI_FILE_INFO + MAX_LEN_FILENAME
        );

        FileInfo = AllocateZeroPool (
            BufferSize
        );
        if (FileInfo == NULL) {
            BreakLoop = TRUE;
        }

        while (!BreakLoop) {
            // EFI_ERROR(Status):- Actual Error
            // EFI_SUCCESS with TmpSize == 0:- Dir End
            TmpSize = BufferSize;
            Status = Dir->Read (
                Dir, &TmpSize,
                FileInfo
            );
            if (
                EFI_ERROR(Status) || TmpSize == 0
            ) break;

            if (
                (FileInfo->Attribute & EFI_FILE_DIRECTORY) != 0
            ) continue; // Must be a file

            if (
                StrLen (FileInfo->FileName) < ShellMin
            ) continue; // File name too short to match

            MatchFile = MyStrBegins (
                (CHAR16 *) ShellStrStart,
                FileInfo->FileName
            );
            if (!MatchFile) continue; // Not a match

            MatchFile = MyStrEnds (
                (CHAR16 *) ShellStrEnd,
                FileInfo->FileName
            );
            if (!MatchFile) continue; // Must be efi file

            if (FileList == NULL) {
                FileList = StrDuplicate (
                    FileInfo->FileName
                );
                if (FileList == NULL) {
                    BreakLoop = TRUE;
                }
            }
            else {
                TmpList = FileList;         // Original FileList - Stash
                FileList = PoolPrint (
                    L"%s,%s",
                    TmpList,
                    FileInfo->FileName
                );
                if (FileList != NULL) {
                    MY_FREE_POOL(TmpList);  // Original FileList - Free
                }
                else {
                    FileList = TmpList;     // Original FileList - Use
                    BreakLoop = TRUE;
                }
            }
        } // while

        MY_FREE_POOL(FileInfo);

        Dir->Close (Dir);
        Root->Close (Root);
    } // for

    MY_FREE_POOL(HandleBuffer);

    return FileList;
} // static CHAR16 * DynamicShellList()

static
BOOLEAN ShowInfoShell (
    CHAR16                   *ToolPurpose,
    LOADER_ENTRY            **ReturnEntryItem OPTIONAL
) {
    #if REFIT_DEBUG > 0
    BOOLEAN CheckMute = FALSE;
    #endif

    UINTN                     i;
    CHAR16                   *TmpList;
    CHAR16                   *FileList;
    CHAR16                   *ShellPath;
    CHAR16                   *ShellFiles;
    BOOLEAN                   BreakLoop;

    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;


    do {
        if (RunOnce) break;

        ToolInfoMenu = InitToolMenu (
            ToolPurpose,
            LABEL_SHELL,
            BUILTIN_ICON_TOOL_SHELL
        );
        if (ToolInfoMenu == NULL) break;

        FileList  =  NULL;
        BreakLoop = FALSE;

        i = 0;
        while (1) {
            ShellPath = FindCommaDelimited (
                AllToolLocations, i++
            );
            if (ShellPath == NULL) break;

            TmpList = DynamicShellList (
                ShellPath
            );
            if (TmpList != NULL) {
                if (FileList == NULL) {
                    FileList = StrDuplicate (
                        TmpList
                    );
                }
                else {
                    // Repurpose ShellPath
                    MY_FREE_POOL(ShellPath);
                    ShellPath = FileList;      // Original FileList - Stash

                    FileList = PoolPrint (
                        L"%s,%s",
                        ShellPath,
                        TmpList
                    );
                    if (FileList == NULL) {
                        FileList = ShellPath;  // Original FileList - Use
                        BreakLoop = TRUE;
                    }
                }

                MY_FREE_POOL(TmpList);

                // Before 'ShellPath' free!!
                if (BreakLoop) break;
            }

            MY_FREE_POOL(ShellPath);
        } // while {Infinite}

        ShellFiles = (
            FileList != NULL
        ) ? PoolPrint (
            L"%s,%s",
            SHELL_FILES,
            FileList
        ) : NULL;

        MY_FREE_POOL(FileList);

        if (ShellFiles == NULL) {
            ShellFiles = StrDuplicate (
                SHELL_FILES
            );
        }

        if (ShellFiles != NULL) {
            FindTool (
                AllToolLocations, ShellFiles,
                ToolPurpose, BUILTIN_ICON_TOOL_SHELL,
                TRUE, TRUE, TAG_SHELL
            );

            MY_FREE_POOL(ShellFiles);
        }

        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_SET;
        #endif
        ScanFirmwareDefined (
            1, L"Shell",
            BuiltinIcon (BUILTIN_ICON_TOOL_SHELL),
            TAG_SHELL
        );
        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_OFF;
        #endif

        HandleToolMenu (
            &ToolInfoMenu,
            (REFIT_MENU_ENTRY **) ShellEntryItems,
            ShellEntryItemsCount
        );

        RunOnce = TRUE;
    } while (0); // This 'loop' only runs once

    return HandleToolSelection (
        ToolInfoMenu, ReturnEntryItem,
        (LOADER_ENTRY ***) &ShellEntryItems
    );
} // static BOOLEAN ShowInfoShell()

static
BOOLEAN ShowInfoGPTSync (
    CHAR16                    *ToolPurpose,
    LOADER_ENTRY             **ReturnEntryItem OPTIONAL
) {
    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;


    do {
        if (RunOnce) break;

        ToolInfoMenu = InitToolMenu (
            ToolPurpose,
            LABEL_GPTSYNC,
            BUILTIN_ICON_TOOL_PART
        );
        if (ToolInfoMenu == NULL) break;

        FindTool (
            AllToolLocations, GPTSYNC_FILES,
            ToolPurpose, BUILTIN_ICON_TOOL_PART,
            TRUE, FALSE, TAG_GPTSYNC
        );

        HandleToolMenu (
            &ToolInfoMenu,
            (REFIT_MENU_ENTRY **) GPTSyncEntryItems,
            GPTSyncEntryItemsCount
        );
    } while (0); // This 'loop' only runs once

    RunOnce = TRUE;

    return HandleToolSelection (
        ToolInfoMenu, ReturnEntryItem,
        (LOADER_ENTRY ***) &GPTSyncEntryItems
    );
} // static BOOLEAN ShowInfoGPTSync()

static
BOOLEAN ShowInfoGDisk (
    CHAR16                    *ToolPurpose,
    LOADER_ENTRY             **ReturnEntryItem OPTIONAL
) {
    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;


    do {
        if (RunOnce) break;

        ToolInfoMenu = InitToolMenu (
            ToolPurpose,
            LABEL_GDISK,
            BUILTIN_ICON_TOOL_PART
        );
        if (ToolInfoMenu == NULL) break;

        FindTool (
            AllToolLocations, GDISK_FILES,
            ToolPurpose, BUILTIN_ICON_TOOL_PART,
            TRUE, FALSE, TAG_GDISK
        );

        HandleToolMenu (
            &ToolInfoMenu,
            (REFIT_MENU_ENTRY **) GDiskEntryItems,
            GDiskEntryItemsCount
        );
    } while (0); // This 'loop' only runs once

    RunOnce = TRUE;

    return HandleToolSelection (
        ToolInfoMenu, ReturnEntryItem,
        (LOADER_ENTRY ***) &GDiskEntryItems
    );
} // static BOOLEAN ShowInfoGDisk()

static
BOOLEAN ShowInfoMOK (
    CHAR16                    *ToolPurpose,
    LOADER_ENTRY             **ReturnEntryItem OPTIONAL
) {
    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;


    do {
        if (RunOnce) break;

        ToolInfoMenu = InitToolMenu (
            ToolPurpose,
            LABEL_MOK,
            BUILTIN_ICON_TOOL_MOK
        );
        if (ToolInfoMenu == NULL) break;

        FindTool (
            AllToolLocations, MOK_FILES,
            ToolPurpose, BUILTIN_ICON_TOOL_MOK,
            FALSE, TRUE, TAG_MOK
        );

        HandleToolMenu (
            &ToolInfoMenu,
            (REFIT_MENU_ENTRY **) MOKEntryItems,
            MOKEntryItemsCount
        );
    } while (0); // This 'loop' only runs once

    RunOnce = TRUE;

    return HandleToolSelection (
        ToolInfoMenu, ReturnEntryItem,
        (LOADER_ENTRY ***) &MOKEntryItems
    );
} // static BOOLEAN ShowInfoMOK()

static
BOOLEAN ShowInfoFwUpdate (
    CHAR16                    *ToolPurpose,
    LOADER_ENTRY             **ReturnEntryItem OPTIONAL
) {
    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;


    do {
        if (RunOnce) break;

        ToolInfoMenu = InitToolMenu (
            ToolPurpose,
            LABEL_FWUPDATE,
            BUILTIN_ICON_TOOL_FWUPDATE
        );
        if (ToolInfoMenu == NULL) break;

        FindTool (
            AllToolLocations, FWUPDATE_FILES,
            ToolPurpose, BUILTIN_ICON_TOOL_FWUPDATE,
            FALSE, TRUE, TAG_FWUPDATE
        );

        HandleToolMenu (
            &ToolInfoMenu,
            (REFIT_MENU_ENTRY **) FwUpdateEntryItems,
            FwUpdateEntryItemsCount
        );
    } while (0); // This 'loop' only runs once

    RunOnce = TRUE;

    return HandleToolSelection (
        ToolInfoMenu, ReturnEntryItem,
        (LOADER_ENTRY ***) &FwUpdateEntryItems
    );
} // static BOOLEAN ShowInfoFwUpdate()

static
BOOLEAN ShowInfoNetBoot (
    CHAR16                    *ToolPurpose,
    LOADER_ENTRY             **ReturnEntryItem OPTIONAL
) {
    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;


    do {
        if (RunOnce) break;

        ToolInfoMenu = InitToolMenu (
            ToolPurpose,
            LABEL_NETBOOT,
            BUILTIN_ICON_TOOL_NETBOOT
        );
        if (ToolInfoMenu == NULL) break;

        FindTool (
            AllToolLocations, NETBOOT_FILES,
            ToolPurpose, BUILTIN_ICON_TOOL_NETBOOT,
            FALSE, TRUE, TAG_NETBOOT
        );

        HandleToolMenu (
            &ToolInfoMenu,
            (REFIT_MENU_ENTRY **) NetBootEntryItems,
            NetBootEntryItemsCount
        );
    } while (0); // This 'loop' only runs once

    RunOnce = TRUE;

    return HandleToolSelection (
        ToolInfoMenu, ReturnEntryItem,
        (LOADER_ENTRY ***) &NetBootEntryItems
    );
} // static BOOLEAN ShowInfoNetBoot()

static
BOOLEAN ShowInfoCleanNvram (
    CHAR16                    *ToolPurpose
) {
    INTN                       DefaultEntry;
    UINTN                      i, j;
    UINTN                      MenuExit;
    CHAR16                    *FilePath;
    CHAR16                    *FileName;
    BOOLEAN                    RetVal;
    MENU_STYLE_FUNC            Style;
    REFIT_MENU_ENTRY          *ChosenOption;
    REFIT_MENU_ENTRY          *MenuEntryCleanNvram;

    static BOOLEAN             RunOnce = FALSE;
    static REFIT_MENU_SCREEN  *ToolInfoMenu = NULL;


    do {
        if (RunOnce) break;

        ToolInfoMenu = AllocateZeroPool (
            sizeof (REFIT_MENU_SCREEN)
        );
        if (ToolInfoMenu == NULL) break;

        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_LINE_THIN_SEP, L"Prepare Menu Screen");
        ALT_LOG(1, LOG_LINE_NORMAL, L"Screen Title:- 'Run %s Info'", ToolPurpose);
        #endif

        ToolInfoMenu->TitleImage = BuiltinIcon (BUILTIN_ICON_TOOL_NVRAMCLEAN);
        ToolInfoMenu->Title      = StrDuplicate (LABEL_CLEAN_NVRAM          );
        ToolInfoMenu->Hint1      = StrDuplicate (RETURN_MAIN_SCREEN_HINT    );
        ToolInfoMenu->Hint2      = StrDuplicate (L""                        );

        AddMenuInfoLine (ToolInfoMenu, L"The tool binary must be placed in one of the paths below", FALSE);
        AddMenuInfoLine (ToolInfoMenu, L" - The first file found in the order listed will be used", FALSE);
        AddMenuInfoLine (ToolInfoMenu, L" - You will be returned to the main menu if not found",    FALSE);
        AddMenuInfoLine (ToolInfoMenu, L"",                                                         FALSE);

        i = 0;
        while (1) {
            FilePath = FindCommaDelimited (
                GlobalConfig.ToolLocations, i++
            );
            if (FilePath == NULL) break;

            j = 0;
            while (1) {
                FileName = FindCommaDelimited (
                    NVRAMCLEAN_FILES, j++
                );
                if (FileName == NULL) break;

                AddMenuInfoLine (
                    ToolInfoMenu,
                    PoolPrint (L"%s\\%s", FilePath, FileName),
                    TRUE
                );

                MY_FREE_POOL(FileName);
            } // while {Infinite} (Inner)

            MY_FREE_POOL(FilePath);
        } // while {Infinite} (Outer)

        AddMenuInfoLine (ToolInfoMenu, L"", FALSE);

        MenuEntryCleanNvram = AllocateZeroPool (
            sizeof (REFIT_MENU_ENTRY)
        );
        if (MenuEntryCleanNvram == NULL) {
            FreeMenuScreen (&ToolInfoMenu);
            break;
        }

        MenuEntryCleanNvram->Title = StrDuplicate (ToolPurpose);
        MenuEntryCleanNvram->Tag   = TAG_BASE;
        AddMenuEntry (ToolInfoMenu, MenuEntryCleanNvram);

        RetVal = GetMenuEntryReturn (&ToolInfoMenu);
        if (!RetVal) FreeMenuScreen (&ToolInfoMenu);
    } while (0); // This 'loop' only runs once

    if (ToolInfoMenu == NULL) {
        RetVal = HandleExitShowInfo();
    }
    else {
        ChosenOption = NULL;
        DefaultEntry = 9999; // Use the Max Index
        Style = (
            AllowGraphicsMode
        ) ? GraphicsMenuStyle : TextMenuStyle;
        MenuExit = DrawMenuScreen (
            ToolInfoMenu, Style,
            &DefaultEntry, &ChosenOption
        );

        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_LINE_NORMAL,
            L"Returned '%d' (%s) from Menu Screen Option in '%a' Call ... %s",
            MenuExit, MenuExitInfo (MenuExit), __func__, ChosenOption->Title
        );
        LOG_MSG("Received User Input:");
        LOG_MSG("%s  - %s", OffsetNext, ChosenOption->Title);
        LOG_MSG("\n\n");
        #endif

        RetVal = (
            MenuExit == MENU_EXIT_ENTER &&
            ChosenOption->Tag == TAG_BASE
        ) ? TRUE : FALSE;
    }

    RunOnce = TRUE;

    return RetVal;
} // static BOOLEAN ShowInfoCleanNvram()

static
VOID AboutRefindPlus (VOID) {
    #if REFIT_DEBUG > 0
    BOOLEAN            CheckMute = FALSE;
    #endif

    EFI_STATUS         Status;
    UINT32             CsrStatus;
    CHAR16            *TmpStr;
    INTN               DefaultEntry;
    UINTN              BufferLen;
    UINTN              ScreenW;
    UINTN              ScreenH;
    BOOLEAN            RetVal;
    MENU_STYLE_FUNC    Style;
    REFIT_MENU_SCREEN *AboutMenu;

    static UINTN       ScreenSize = 0;


    AboutMenu = AllocateZeroPool (
        sizeof (REFIT_MENU_SCREEN)
    );
    if (AboutMenu == NULL) {
        return;
    }

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_THIN_SEP, L"Prepare Menu Screen");
    ALT_LOG(1, LOG_LINE_NORMAL, L"Screen Title:- '%s'", LABEL_ABOUT);
    #endif

    AboutMenu->TitleImage = BuiltinIcon (BUILTIN_ICON_FUNC_ABOUT                 );
    AboutMenu->Title      = PoolPrint (L"%s %s", LABEL_ABOUT, REFINDPLUS_VERSION );
    AboutMenu->Hint1      = StrDuplicate (L"Press 'Enter' to Return to Main Menu");
    AboutMenu->Hint2      = StrDuplicate (L""                                    );

    AboutMenu->InfoLines  = (CHAR16 **) AllocateZeroPool (
        sizeof (CHAR16 *)
    );
    if (AboutMenu->InfoLines == NULL) {
        FreeMenuScreen (&AboutMenu);

        // Early Return
        return;
    }

    AddMenuInfoLine (
        AboutMenu,
        PoolPrint (
            L"Built with %s on %s/%s%s",
            ThisDevKit, OurTypeTag,
            OurToolTag, OurFlagTag
        ),
        TRUE
    );

    if (ScreenSize == 0) {
        egGetScreenSize (&ScreenW, &ScreenH);
        ScreenSize = (
            ScreenW >= ScreenH
        ) ? ScreenW :  ScreenH;
    }

    TmpStr = StrDuplicate (VendorInfo);
    // More than ~65 causes empty info page on 800x600 display
    // Current preamble length is 21
    BufferLen = MAX_LINE_LENGTH - 21;
    if (ScreenSize < 801) {
        LimitStringLength (TmpStr, BufferLen);
    }
    AddMenuInfoLine (
        AboutMenu,
        PoolPrint (
            L"Firmware           : %s",
            TmpStr
        ),
        TRUE
    );
    MY_FREE_POOL(TmpStr);

    AddMenuInfoLine (
        AboutMenu,
        PoolPrint (
            L"Platform           : %s",
            ArchType
        ),
        TRUE
    );

    AddMenuInfoLine (
        AboutMenu,
        PoolPrint (
            L"EFI Version        : %s %d.%02d%s",
            (EfiMajorVersion > 1) ? L"UEFI" : L"EFI",
            EfiMajorVersion,
            gST->Hdr.Revision & ((1 << 16) - 1),
            (WarnVersionEFI)
                ? L" (Spoof by Others)"
                : (
                    SetSysTab
                ) ? L" (Self Spoof)" : L""
        ),
        TRUE
    );

    AddMenuInfoLine (
        AboutMenu,
        PoolPrint (
            L"Legacy Boot        : %s",
            FlagCSM
        ),
        TRUE
    );

    // Always show CSR status on  Mac.
    // Even if Mac OS is not detected.
    // Only if Mac OS is active on PC.
    if (AppleFirmware || HasMacOS) {
        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_SET;
        #endif
        if (GlobalConfig.DynamicCSR != -1 &&
            GlobalConfig.DynamicCSR !=  1
        ) {
            Status = GetCsrStatus (&CsrStatus);
        }
        else {
            Status = EFI_SUCCESS;

            MY_FREE_POOL(gCsrStatus);
            gCsrStatus = StrDuplicate (
                (GlobalConfig.DynamicCSR == 1)
                    ? L"Dynamic SIP/SSV Enable"
                    : L"Dynamic SIP/SSV Disable"
            );
        }
        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_OFF;
        #endif

        TmpStr = (!EFI_ERROR(Status))
            ? StrDuplicate (gCsrStatus)
            : PoolPrint (L"%s ... %r", gCsrStatus, Status);
        // More than ~65 causes empty info page on 800x600 display
        // Current preamble length is 21
        if (ScreenSize < 801) LimitStringLength (TmpStr, BufferLen);

        AddMenuInfoLine (
            AboutMenu,
            PoolPrint (
                L"CSR Setting        : %s",
                TmpStr
            ),
            TRUE
        );
        MY_FREE_POOL(TmpStr);
    }

    AddMenuInfoLine (
        AboutMenu,
        PoolPrint (
            L"Secure Boot %s : %s",
            (AppleFirmware)   ? L"(UEFI)"                    : L"      ",
            (SecureFlag)
                ? (ShimFound) ? L"Active and Shim Present"   : L"Active but Shim Absent"
                : (ShimFound) ? L"Inactive but Shim Present" : L"Inactive and Shim Absent"
        ),
        TRUE
    );

    TmpStr = egScreenDescription();
    // More than ~65 causes empty info page on 800x600 display ... '21' is current preamble length
    if (ScreenSize < 801) LimitStringLength (TmpStr, BufferLen);
    AddMenuInfoLine (AboutMenu, PoolPrint (L"Screen Mode/Output : %s", TmpStr), TRUE);
    MY_FREE_POOL(TmpStr);

    AddMenuInfoLine (AboutMenu, L"",                                                           FALSE);
    AddMenuInfoLine (AboutMenu, L"Copyright 2020-2026 Dayo Akanji & Contributors",             FALSE);
    AddMenuInfoLine (AboutMenu, L"Copyright 2012-2024 Roderick W. Smith (Portions)",           FALSE);
    AddMenuInfoLine (AboutMenu, L"Copyright 2006-2010 Christoph Pfisterer (Portions)",         FALSE);
    AddMenuInfoLine (AboutMenu, L"Copyright The Intel Corporation and Others (Portions)",      FALSE);
    AddMenuInfoLine (AboutMenu, L"",                                                           FALSE);
    AddMenuInfoLine (AboutMenu, L"Provided Under the GNU General Public License (v3/Later)",   FALSE);
    AddMenuInfoLine (AboutMenu, L"www.github.com/RefindPlusRepo/RefindPlus.git (Source Code)", FALSE);
    AddMenuInfoLine (AboutMenu, L"",                                                           FALSE);

    RetVal = GetMenuEntryReturn (&AboutMenu);
    if (RetVal) {
        DefaultEntry = 9999; // Use the Max Index
        Style = (
            AllowGraphicsMode
        ) ? GraphicsMenuStyle : TextMenuStyle;

        DrawMenuScreen (
            AboutMenu, Style,
            &DefaultEntry, NULL
        );
    }

    FreeMenuScreen (&AboutMenu);
} // static VOID AboutRefindPlus()

static
VOID HandleToolRun (
    CHAR16            *TypeStr,
    BOOLEAN            ToolFlag,
    LOADER_ENTRY      *OurLoaderEntry OPTIONAL
) {
    if (!ToolFlag || OurLoaderEntry == NULL) {
        #if REFIT_DEBUG > 0
        LOG_MSG("\n\n");
        #endif

        return;
    }

    #if REFIT_DEBUG > 0
    LOG_MSG("%s  - Load Tool to Run %s", OffsetNext, TypeStr);
    #endif

    StartTool (OurLoaderEntry);
} // static VOID HandleToolRun()

static
VOID PrepToolMenu (
    UINTN              LabelTag
) {
    CHAR16            *TypeStr;
    BOOLEAN            ToolFlag;
    LOADER_ENTRY      *OurEntry;


    switch (LabelTag) {
        case TAG_MOK:           TypeStr = LABEL_MOK         ; break;
        case TAG_SHELL:         TypeStr = LABEL_SHELL       ; break;
        case TAG_GDISK:         TypeStr = LABEL_GDISK       ; break;
        case TAG_GPTSYNC:       TypeStr = LABEL_GPTSYNC     ; break;
        case TAG_MEMTEST:       TypeStr = LABEL_MEMTEST     ; break;
        case TAG_NETBOOT:       TypeStr = LABEL_NETBOOT     ; break;
        case TAG_FWUPDATE:      TypeStr = LABEL_FWUPDATE    ; break;
        case TAG_RECOVERY_MAC:  TypeStr = LABEL_RECOVERY_MAC; break;
        case TAG_RECOVERY_WIN:  TypeStr = LABEL_RECOVERY_WIN; break;
        default:                TypeStr = LABEL_UNKNOWN     ; break;
    } // switch

    #if REFIT_DEBUG > 0
    LOG_MSG("Received User Input:");
    LOG_MSG("%s  - Show 'Run %s Tool' Menu", OffsetNext, TypeStr);
    #endif

    OurEntry = NULL;

    switch (LabelTag) {
        case TAG_MOK:           ToolFlag = ShowInfoMOK         (TypeStr, &OurEntry); break;
        case TAG_SHELL:         ToolFlag = ShowInfoShell       (TypeStr, &OurEntry); break;
        case TAG_GDISK:         ToolFlag = ShowInfoGDisk       (TypeStr, &OurEntry); break;
        case TAG_GPTSYNC:       ToolFlag = ShowInfoGPTSync     (TypeStr, &OurEntry); break;
        case TAG_MEMTEST:       ToolFlag = ShowInfoMemTest     (TypeStr, &OurEntry); break;
        case TAG_NETBOOT:       ToolFlag = ShowInfoNetBoot     (TypeStr, &OurEntry); break;
        case TAG_FWUPDATE:      ToolFlag = ShowInfoFwUpdate    (TypeStr, &OurEntry); break;
        case TAG_RECOVERY_MAC:  ToolFlag = ShowInfoRecoveryMac (TypeStr, &OurEntry); break;
        case TAG_RECOVERY_WIN:  ToolFlag = ShowInfoRecoveryWin (TypeStr, &OurEntry); break;
        default:                ToolFlag = FALSE                                   ; break;
    } // switch

    if (!MyStriCmp (TypeStr, LABEL_UNKNOWN)) {
        HandleToolRun (
            TypeStr,
            ToolFlag,
            OurEntry
        );
    }
} // static VOID PrepToolMenu()

// DA-TAG: Caller responsible for returned buffer
EFI_STATUS GetHardwareNvramVariable (
    IN  CHAR16    *VariableName,
    IN  EFI_GUID  *VendorGuid,
    OUT VOID     **VariableData,
    OUT UINTN     *VariableSize  OPTIONAL
) {
    EFI_STATUS     Status;
    UINTN          BufferSize;
    VOID          *TmpBuffer;


    // Pass in a zero-size buffer to find the required buffer size.
    // If the variable exists, the status should be EFI_BUFFER_TOO_SMALL and BufferSize updated.
    // Any other status means the variable does not exist.
    BufferSize = 0;
    TmpBuffer  = NULL;
    Status = REFIT_CALL_5_WRAPPER(
        gRT->GetVariable, VariableName,
        VendorGuid, NULL,
        &BufferSize, TmpBuffer
    );
    if (Status != EFI_BUFFER_TOO_SMALL) {
        return EFI_NOT_FOUND;
    }

    TmpBuffer = AllocatePool (BufferSize);
    if (TmpBuffer == NULL) {
        return EFI_OUT_OF_RESOURCES;
    }

    // Retry with the correct buffer size.
    Status = REFIT_CALL_5_WRAPPER(
        gRT->GetVariable, VariableName,
        VendorGuid, NULL,
        &BufferSize, TmpBuffer
    );
    if (EFI_ERROR(Status) || BufferSize < 1) {
        MY_FREE_POOL(TmpBuffer);
        *VariableData = NULL;
        *VariableSize = 0;

        return EFI_LOAD_ERROR;
    }

    *VariableData = TmpBuffer;
    *VariableSize = BufferSize;

    return EFI_SUCCESS;
} // EFI_STATUS GetHardwareNvramVariable()

EFI_STATUS SetHardwareNvramVariable (
    IN  CHAR16    *VariableName,
    IN  EFI_GUID  *VendorGuid,
    IN  UINT32     Attributes,
    IN  UINTN      VariableSize,
    IN  VOID      *VariableData OPTIONAL
) {
    EFI_STATUS     Status;
    VOID          *OldBuf;
    UINTN          OldSize;
    BOOLEAN        SettingMatch;


    OldSize = 0;
    OldBuf  = NULL;
    Status  = EFI_LOAD_ERROR;

    if (VariableData != NULL && VariableSize != 0) {
        Status = GetHardwareNvramVariable (
            VariableName,
            VendorGuid,
            &OldBuf, &OldSize
        );
        if (EFI_ERROR(Status) && Status != EFI_NOT_FOUND) {
            // Early Return
            return Status;
        }
    }

    SettingMatch = FALSE;
    if (!EFI_ERROR(Status)) {
        if (VariableData != NULL &&
            VariableSize != 0
        ) {
            // Check for match
            SettingMatch = (
                VariableSize == OldSize &&
                CompareMem (
                    VariableData,
                    OldBuf,
                    VariableSize
                ) == 0
            );
        }
        MY_FREE_POOL(OldBuf);

        if (SettingMatch) {
            // Early Return
            return EFI_ALREADY_STARTED;
        }
    }

    // Store the new value
    Status = OrigSetVariableRT (
        VariableName, VendorGuid,
        Attributes, VariableSize, VariableData
    );

    return Status;
} // EFI_STATUS SetHardwareNvramVariable()

// Record the loader's name/description in the "PreviousBoot" UEFI variable
// if different from what is already stored there.
VOID StoreLoaderName (
    IN CHAR16 *Name
) {
    UINTN      NameSize;


    // Clear current PreviousBoot if TransientBoot is active
    if (GlobalConfig.TransientBoot) {
        EfivarSetRaw (
            &RefindPlusGuid, L"PreviousBoot",
            NULL, 0, TRUE
        );

        return;
    }

    if (Name == NULL) {
        // Early Return
        return;
    }

    NameSize = sizeof (CHAR16) * (StrLen (Name) + 1);
    EfivarSetRaw (
        &RefindPlusGuid, L"PreviousBoot",
        Name, NameSize, TRUE
    );
} // VOID StoreLoaderName()

// Rescan for boot loaders
VOID RescanAll (
    BOOLEAN  Reconnect
) {
    #if REFIT_DEBUG > 0
    BOOLEAN  TmpLevel;
    BOOLEAN  CheckMute = FALSE;
    UINTN    ThislogLevel;
    CHAR16  *MsgStr;
    #endif


    // Default UI Scale
    IconScaleSet                            =                     FALSE;
    ExtremeHiDPI                            =                     FALSE;
    GlobalConfig.IconSizes[ICON_SIZE_BIG]   =     DEFAULT_BIG_ICON_SIZE;
    GlobalConfig.IconSizes[ICON_SIZE_BADGE] = DEFAULT_BIG_ICON_SIZE / 4;
    GlobalConfig.IconSizes[ICON_SIZE_SMALL] =   DEFAULT_SMALL_ICON_SIZE;
    GlobalConfig.IconSizes[ICON_SIZE_MOUSE] =        DEFAULT_MOUSE_SIZE;

    #if REFIT_DEBUG > 0
    TmpLevel = (
        GlobalConfig.LogLevel == 0
    ) ? TRUE : FALSE;
    if (TmpLevel) {
        GlobalConfig.LogLevel = 1;
    }
    MsgStr = L"R E S C A N   K E Y   I T E M S";
    ALT_LOG(1, LOG_STAR_SEPARATOR, L"%s", MsgStr);
    if (TmpLevel) {
        GlobalConfig.LogLevel = 0;
    }

    // Force LogLevel 0
    ThislogLevel = GlobalConfig.LogLevel;
    TmpLevel = (
        ThislogLevel > 0
    ) ? TRUE : FALSE;
    if (TmpLevel) {
        GlobalConfig.LogLevel = 0;
    }
    #endif

    // Reset MainMenu
    FreeList (
        (VOID ***) &(MainMenu->Entries),
        &MainMenu->EntryCount
    );
    MainMenu->Entries    = NULL;
    MainMenu->EntryCount =    0;

    // ConnectAllDriversToAllControllers() can result in system hangs
    // with defective filesystem drivers, so only do it if necessary.
    if (Reconnect) {
        // Always rescan for DXE drivers when connecting drivers here
        ForceRescanDXE = TRUE;
        ConnectAllDriversToAllControllers();
        ForceRescanDXE = GlobalConfig.RescanDXE;

        ScanVolumes();
    }

    // Read Config
    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_SET;

    // Reset LogLevel
    if (TmpLevel) {
        GlobalConfig.LogLevel = ThislogLevel;
    }
    #endif

    ReadConfig (GlobalConfig.ConfigFilename);

    #if REFIT_DEBUG > 0
    // Re-Force LogLevel 0
    ThislogLevel = GlobalConfig.LogLevel;
    TmpLevel = (
        ThislogLevel > 0
    ) ? TRUE : FALSE;
    if (TmpLevel) {
        GlobalConfig.LogLevel = 0;
    }
    #endif

    // Fix Icon Scales
    FixIconScale();

    if (OverrideSB) {
        GlobalConfig.DirectBoot = FALSE;
        GlobalConfig.TextOnly   =  TRUE;
        GlobalConfig.Timeout    = MainMenu->TimeoutSeconds = 0;
    }
    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;
    #endif

    ScanForBootloaders();

    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_SET;
    #endif

    ScanForTools();

    if (OverrideSB) {
        pdInitialize();
    }

    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;

    ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");

    // Reset LogLevel
    if (TmpLevel) {
        GlobalConfig.LogLevel = ThislogLevel;
    }
    #endif
} // VOID RescanAll()

#ifdef __MAKEWITH_TIANO
// Minimal initialisation function
static
VOID InitializeLib (
    IN EFI_HANDLE         ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
) {
    gImageHandle =                  ImageHandle;
    gST          =                  SystemTable;
    gBS          =    SystemTable->BootServices;
    gRT          = SystemTable->RuntimeServices;
    gDS          =                         NULL;
    EfiGetSystemConfigurationTable (
        &gEfiDxeServicesTableGuid,
        (VOID **) &gDS
    );

    // Upgrade EFI_BOOT_SERVICES.HandleProtocol
    gBS->HandleProtocol = HandleProtocolEx;
    gBS->Hdr.CRC32      = 0;
    REFIT_CALL_3_WRAPPER(
        gBS->CalculateCrc32, gBS,
        gBS->Hdr.HeaderSize, &gBS->Hdr.CRC32
    );
} // static VOID InitializeLib()
#endif

// Set up program UEFI Secure Boot extensions.
// Returns TRUE on success or FALSE otherwise.
static
BOOLEAN SecureBootSetup (VOID) {
    EFI_STATUS Status;
    BOOLEAN    Retval;


    SecureFlag = secure_mode();
    ShimFound  =  ShimLoaded();
    Retval     =         FALSE;
    SecureBootFailure =  FALSE;

    if (SecureFlag && ShimFound) {
        Status = security_policy_install();
        if (EFI_ERROR(Status)) {
            SecureBootFailure = TRUE;
        }
        else {
            Retval = TRUE;
        }
    }

    return Retval;
} // static BOOLEAN SecureBootSetup()

// Remove our own Secure Boot extensions.
// Returns TRUE on success, FALSE otherwise
static
BOOLEAN SecureBootUninstall (VOID) {
    EFI_STATUS  Status;
    CHAR16     *MsgStr;
    BOOLEAN     Success;


    Success = TRUE;
    if (SecureFlag) {
        Status = security_policy_uninstall();
        if (EFI_ERROR(Status)) {
            Success = FALSE;
            BeginTextScreen (L"Secure Boot Policy Failure");

            MsgStr = L"Failed to Uninstall MOK Secure Boot Extensions ... Forcing Shutdown in 9 Seconds";

            #if REFIT_DEBUG > 0
            LOG_MSG("%s", MsgStr);
            END_TAG();
            #endif

            ShowErrorUglyText (MsgStr, NEXTLINE);
            PauseSeconds (9);

            REFIT_CALL_4_WRAPPER(
                gRT->ResetSystem, EfiResetShutdown,
                EFI_SUCCESS, 0, NULL
            );
        }
    }

    return Success;
} // static BOOLEAN SecureBootUninstall()

static
VOID ConfigFilenameSync (VOID) {
    if (GlobalConfig.ConfigFilename == NULL) {
        GlobalConfig.ConfigFilename  = L"refindplus.conf";
    }
} // static VOID ConfigFilenameSync()

// Sets the global configuration filename.
// The "-c" commandline option takes precedence.
static
VOID SetConfigFilename (
    EFI_HANDLE                  ImageHandle
) {
    #if REFIT_DEBUG > 0
    BOOLEAN                     CheckMute = FALSE;
    #endif

    EFI_STATUS                  Status;
    CHAR16                     *Options;
    CHAR16                     *FileName;
    CHAR16                     *SubString;
    CHAR16                     *MsgStr;
    EFI_LOADED_IMAGE_PROTOCOL  *Info;


    Status = REFIT_CALL_3_WRAPPER(
        gBS->HandleProtocol, ImageHandle,
        &LoadedImageProtocol, (VOID **) &Info
    );
    if (EFI_ERROR(Status) || Info->LoadOptionsSize < 1) {
        SubString = NULL;
    }
    else {
        Options   = (CHAR16 *) Info->LoadOptions;
        SubString = MyStrStr (Options, L" -c ");
    }

    if (SubString == NULL) {
        ConfigFilenameSync();

        return;
    }

    #if REFIT_DEBUG > 0
    LOG_MSG("Set Config Filename from Command Line Option:");
    LOG_MSG("\n");
    #endif

    FileName = StrDuplicate (&SubString[4]);
    LimitStringLength (FileName, 256);

    if (FileName != NULL && FileExists (SelfDir, FileName)) {
        GlobalConfig.ConfigFilename = FileName;

        #if REFIT_DEBUG > 0
        LOG_MSG("  - Config File:- '%s'", FileName);
        LOG_MSG("\n\n");
        #endif

        // Do Not Free FileName
        return;
    }

    MY_FREE_POOL(FileName);

    MsgStr = L"** WARN: Specified Config File *NOT* Found";
    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_SET;
    #endif
    REFIT_CALL_2_WRAPPER(
        gST->ConOut->SetAttribute,
        gST->ConOut, ATTR_ERROR
    );
    PrintUglyText (MsgStr, NEXTLINE);
    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;

    LOG_MSG("%s", MsgStr);
    LOG_MSG("\n\n");
    #endif

    PauseSeconds (9);
    ConfigFilenameSync();
} // static VOID SetConfigFilename()

// Adjust the GlobalConfig.DefaultSelection variable: Replace all "+" elements with the
//  PreviousBoot variable, if it is available. If it is not available, delete that element.
static
VOID AdjustDefaultSelection (VOID) {
    #if REFIT_DEBUG > 0
    CHAR16     *TmpStr;
    #endif

    EFI_STATUS  Status;
    UINTN       i;
    CHAR16     *Element;
    CHAR16     *NewCommaDelimited;
    CHAR16     *PreviousBoot;
    BOOLEAN     FoundOnce;
    BOOLEAN     FormatLog;
    BOOLEAN     Ignore;


    #if REFIT_DEBUG > 0
    LOG_MSG("U P D A T E   D E F A U L T   S E L E C T I O N");
    #endif

    i = 0;
    FoundOnce    =         FormatLog = FALSE;
    PreviousBoot = NewCommaDelimited =  NULL;
    while (GlobalConfig.DefaultSelection != NULL && !FoundOnce) {
        Element = FindCommaDelimited (
            GlobalConfig.DefaultSelection, i++
        );
        if (Element == NULL) break;

        Ignore = FALSE;
        if (MyStriCmp (Element, L"+")) {
            if (GlobalConfig.TransientBoot            &&
                GlobalConfig.DefaultSelection != NULL &&
                StrLen (GlobalConfig.DefaultSelection) > 1
            ) {
                Ignore    =  TRUE;
                FormatLog = FALSE;
            }

            if (!Ignore) {
                #if REFIT_DEBUG > 0
                LOG_MSG("\n");
                #endif

                FormatLog = TRUE;
                MY_FREE_POOL(Element);
                Status = EfivarGetRaw (
                    &RefindPlusGuid, L"PreviousBoot",
                    (VOID **) &PreviousBoot, NULL
                );
                if (!EFI_ERROR(Status)) {
                    Element = PreviousBoot;
                }
            }
        }

        if (!Ignore         &&
            Element != NULL &&
            StrLen (Element) > 0
        ) {
            #if REFIT_DEBUG > 0
            if (FormatLog) {
                TmpStr = L"Changed to Previous Selection";
            }
            else {
                TmpStr = L"Changed to Preferred Selection";
                LOG_MSG("\n");
            }
            BRK_MIN("INFO: ");
            LOG_MSG("%s:- '%s'", TmpStr, Element);
            #endif

            FoundOnce = TRUE;
            MergeStrings (&NewCommaDelimited, Element, L',');
        }

        MY_FREE_POOL(Element);
    } // while

    #if REFIT_DEBUG > 0
    if (!FoundOnce) {
        if (!FormatLog) {
            BRK_MIN("\n");
        }
        BRK_MIN("INFO: ");
        LOG_MSG("No Change to Default Selection");
    }
    BRK_MOD("\n\n");
    #endif

    MY_FREE_POOL(GlobalConfig.DefaultSelection);
    GlobalConfig.DefaultSelection = NewCommaDelimited;
} // static VOID AdjustDefaultSelection()


#if REFIT_DEBUG > 0
static
VOID LogRevisionInfo (
    EFI_TABLE_HEADER *Hdr,
    CHAR16           *Name,
    UINT16            CompileSize,
    BOOLEAN           DoEFICheck
) {
    static BOOLEAN    FirstRun = TRUE;


    if (FirstRun) {
        LOG_MSG("\n\n");
    }
    else {
        LOG_MSG("\n");
    }
    FirstRun = FALSE;

    LOG_MSG(
        "%s:- '%-4s %d.%02d'",
        Name,
        DoEFICheck ? (((Hdr->Revision >> 16U) > 1) ? L"UEFI" : L"EFI") : L"Ver",
        Hdr->Revision >> 16U,
        Hdr->Revision & 0xffff
    );

    if (Hdr->HeaderSize == CompileSize) {
        LOG_MSG(
            " (HeaderSize %d)",
            Hdr->HeaderSize
        );
    }
    else {
        LOG_MSG(
            " (HeaderSize %d ... %d CompileSize)",
            Hdr->HeaderSize, CompileSize
        );
    }
} // static VOID LogRevisionInfo()

// Log basic information to the log file.
static
VOID LogBasicInfo (
    BOOLEAN     GotMOK
) {
    EFI_STATUS  Status;
    CHAR16     *MsgStr;
    UINTN       CheckSize;
    UINT64      MaximumVariableSize;
    UINT64      MaximumVariableStorageSize;
    UINT64      RemainingVariableStorageSize;
    EFI_GUID    ConsoleControlProtocolGuid = EFI_CONSOLE_CONTROL_PROTOCOL_GUID;


    LogRevisionInfo (&gST->Hdr, L"    System Table", sizeof (*gST),  TRUE);
    LogRevisionInfo (&gBS->Hdr, L"   Boot Services", sizeof (*gBS),  TRUE);
    LogRevisionInfo (&gRT->Hdr, L"Runtime Services", sizeof (*gRT),  TRUE);
    if (gDS != NULL) {
        LogRevisionInfo (&gDS->Hdr, L"    DXE Services", sizeof (*gDS), FALSE);
    }
    else {
        LOG_MSG("\n");
        LOG_MSG("    DXE Services:- 'Not Found' ... Some Functionality Will be Lost!!");
    }
    LOG_MSG("\n\n");

    if (WarnVersionEFI || WarnRevisionUEFI) {
        LOG_MSG(
            "** WARN: Inconsistent %s Detected",
            (WarnVersionEFI)
                ? L"EFI Versions"
                : L"UEFI Revisions"
        );
        LOG_MSG("\n\n");
    }

    /* NVram Storage Info */
    LOG_MSG("Non-Volatile Memory:");
    if ((gST->Hdr.Revision >> 16U) == 1 ||
        (gBS->Hdr.Revision >> 16U) == 1 ||
        (gRT->Hdr.Revision >> 16U) == 1
    ) {
        // QVI *IS NOT* supported on EFI 1.x or spoofed UEFI 2
        LOG_MSG("%s*** Skipped QueryVariableInfo Call ***", OffsetNext);
    }
    else {
        // Running UEFI 2
        CheckSize = MY_OFFSET_OF(
            EFI_RUNTIME_SERVICES, QueryVariableInfo
        ) + sizeof(gRT->QueryVariableInfo);
        if (gRT->Hdr.HeaderSize < CheckSize) {
            WarnMissingQVInfo = TRUE;

            LOG_MSG("\n\n");
            LOG_MSG("** WARN: Irregular UEFI 2.x Implementation Detected");
            LOG_MSG("%s         Program Behaviour *IS NOT* Defined", OffsetNext);
        }
        else {
            Status = REFIT_CALL_4_WRAPPER(
                gRT->QueryVariableInfo, AccessFlagsBoot,
                &MaximumVariableStorageSize, &RemainingVariableStorageSize, &MaximumVariableSize
            );
            if (EFI_ERROR(Status)) {
                LOG_MSG("\n\n");
                LOG_MSG("** WARN: Could *NOT* Retrieve Non-Volatile Memory Details");
            }
            else {
                if (AppleFirmware) {
                    // DA-TAG: Investigate This
                    //         Do not log output on Apple firmware
                    //         Currently gives inaccurate output
                    LOG_MSG("%s** Redacted Invalid Output from QVI **", OffsetNext);
                }
                else {
                    LOG_MSG("%s  - Total Storage         : %ld", OffsetNext,   MaximumVariableStorageSize);
                    LOG_MSG("%s  - Remaining Available   : %ld", OffsetNext, RemainingVariableStorageSize);
                    LOG_MSG("%s  - Maximum Variable Size : %ld", OffsetNext,          MaximumVariableSize);
                }
            }
        }
    } // if gRT->Hdr.Revision
    LOG_MSG("\n\n");

    /**
     * Report natively available video output devices. We do not actually
     * use them, so just use MsgStr as a throwaway pointer to the protocol.
    **/
    LOG_MSG("ConsoleOut Modes:");

    Status = LibLocateProtocol (
        &ConsoleControlProtocolGuid,
        (VOID **) &MsgStr
    );
    LOG_MSG(
        "%s  - %sMode = Text           : %s",
        OffsetNext,
        (AppleFirmware)   ? L"ConOut " : L"",
        EFI_ERROR(Status) ? L" NO"     : L"YES"
    );
    MY_FREE_POOL(MsgStr);

    Status = REFIT_CALL_3_WRAPPER(
        gBS->HandleProtocol, gST->ConsoleOutHandle,
        &gEfiUgaDrawProtocolGuid, (VOID **) &MsgStr
    );
    LOG_MSG(
        "%s  - %sMode = Graphics (UGA) : %s",
        OffsetNext,
        (AppleFirmware)   ? L"ConOut " : L"",
        EFI_ERROR(Status) ? L" NO"     : L"YES"
    );
    MY_FREE_POOL(MsgStr);

    Status = REFIT_CALL_3_WRAPPER(
        gBS->HandleProtocol, gST->ConsoleOutHandle,
        &gEfiGraphicsOutputProtocolGuid, (VOID **) &MsgStr
    );
    LOG_MSG(
        "%s  - %sMode = Graphics (GOP) : %s",
        OffsetNext,
        (AppleFirmware)     ? L"ConOut " : L"",
        (EFI_ERROR(Status)) ? L" NO"     : L"YES"
    );
    LOG_MSG("\n\n");
    MY_FREE_POOL(MsgStr);

    /* Apple Framebuffers */
    LOG_MSG("Apple Framebuffer Count:- '%d'", AppleFramebuffers);
    LOG_MSG("\n\n");

    /* Secure Boot */
    LOG_MSG("Secure Boot Items:");
    LOG_MSG(
        "%s  - Preloaders:- %s",
        OffsetNext,
        (ShimFound) ? L"  'Active'"  : L"'Inactive'"
    );
    LOG_MSG(
        "%s  - SecureTags:- %s",
        OffsetNext,
        (SecureFlag) ? L"  'Active'"  : L"'Inactive'"
    );
    LOG_MSG(
        "%s  - MOK Extras:- %s",
        OffsetNext,
        (GotMOK) ? L"  'Active'"  : L"'Inactive'"
    );
    LOG_MSG("\n\n");
} // static VOID LogBasicInfo()
#endif

static
VOID ResetCall (
    CHAR16            *TypeStr,
    BOOLEAN            IsRestart
) {
    #if REFIT_DEBUG > 0
    CHAR16            *MsgStr;


    egDisplayMessage (
        TypeStr, &BGColorBase,
        CENTER, 2, L"PauseSeconds"
    );

    MsgStr = (
        IsRestart
    ) ? StrDuplicate (
        L"R U N   S Y S T E M   R E S T A R T"
    ) : StrDuplicate (
        L"R U N   S Y S T E M   S H U T D O W N"
    );
    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
    ALT_LOG(1, LOG_LINE_SEPARATOR, L"%s", MsgStr);
    LOG_MSG("%s", MsgStr);
    LOG_MSG("\n");
    MY_FREE_POOL(MsgStr);

    ALT_LOG(1, LOG_LINE_NORMAL, L"Run %s", TypeStr);
    LOG_MSG("Run %s", TypeStr);
    END_TAG();
    #endif

    // Terminate Screen
    TerminateScreen();

    REFIT_CALL_4_WRAPPER(
        gRT->ResetSystem,
        (IsRestart) ? EfiResetCold : EfiResetShutdown,
        EFI_SUCCESS, 0, NULL
    );

    // Just in case we get this far
    #if REFIT_DEBUG > 0
    MsgStr = PoolPrint (L"%s Failed", TypeStr);
    ALT_LOG(1, LOG_LINE_NORMAL, L"%s!!", MsgStr);
    LOG_MSG("** WARN: %s", MsgStr);
    MY_FREE_POOL(MsgStr);
    #endif
} // static VOID ResetCall()

VOID RefitStall (
    UINTN StallLoops
) {
    UINTN StallIndex;


    for (StallIndex = 0; StallIndex < StallLoops; ++StallIndex) {
        REFIT_CALL_1_WRAPPER(gBS->Stall, 9999);
    } // for

    // DA-TAG: Add Stall Difference
    REFIT_CALL_1_WRAPPER(
        gBS->Stall, (StallIndex + 1)
    );
} // VOID RefitStall()

//
// main entry point
//
EFI_STATUS EFIAPI efi_main (
    EFI_HANDLE         ImageHandle,
    EFI_SYSTEM_TABLE  *SystemTable
) {
    #if REFIT_DEBUG > 0
    CHAR16            *StrSelfGUID;
    CHAR16            *StrSelfUUID;
    BOOLEAN            CheckMute   = FALSE;
    BOOLEAN            ForceNative = FALSE;
    #endif

    #if REFIT_DEBUG > 1
    UINTN              ThislogLevel;
    BOOLEAN            TempLevelFlip;
    #endif

    EFI_STATUS         Status;
    EFI_TIME           Now;
    UINTN              i, j, k;
    UINTN              Trigger;
    UINT8              ResetNVRam;
    INTN               MenuExit;
    CHAR16            *MsgStr;
    CHAR16            *PartMsg;
    CHAR16            *TypeStr;
    CHAR16            *FileName;
    CHAR16            *FilePath;
    CHAR16            *SelectionName;
    CHAR16            *VentoyName;
    CHAR16            *EntryTitle;
    CHAR16            *EntryPath;
    CHAR16            *VarNVram;
    BOOLEAN            FoundTool;
    BOOLEAN            RunOurTool;
    BOOLEAN            MokProtocol;
    BOOLEAN            FoundVentoy;
    BOOLEAN            ForceContinue;
    BOOLEAN            SkipTrustChain;
    BOOLEAN            NvramGuardFlag;
    BOOLEAN            MainLoopRunning;
    BOOLEAN            FoundInstallerMac;
    LOADER_ENTRY      *OurLoaderEntry;
    LEGACY_ENTRY      *OurLegacyEntry;
    REFIT_VOLUME      *EntryVol;
    EFI_INPUT_KEY      key;
    REFIT_MENU_ENTRY  *ChosenOption;


    /* Init Bootstrap */
    InitializeLib (ImageHandle, SystemTable);
    Status = InitRefitLib (ImageHandle);
    if (EFI_ERROR(Status)) {
        return Status;
    }

    /* Stash SystemTable */
    OrigSetVariableRT  = gRT->SetVariable;
    OrigOpenProtocolBS = gBS->OpenProtocol;


    /* Remove Recovery Boot nvRAM Flags */
    ClearRecoveryBootFlags();

    /* Other Preambles */
    REFIT_CALL_2_WRAPPER(
        gRT->GetTime,
        &Now, NULL
    );
    NowYear   =   Now.Year;
    NowMonth  =  Now.Month;
    NowDay    =    Now.Day;
    NowHour   =   Now.Hour;
    NowMinute = Now.Minute;
    NowSecond = Now.Second;

    if (MyStrBegins (L"Apple", gST->FirmwareVendor)) {
        AppleFirmware = TRUE;
        VendorInfo = StrDuplicate (
            gST->FirmwareVendor
        );
    }
    else {
        VendorInfo = (
            gST->FirmwareVendor != NULL
        ) ? PoolPrint (
            L"%s v%d.%02d",
            gST->FirmwareVendor,
            gST->FirmwareRevision >> 16U,
            gST->FirmwareRevision & 0xFFFF
        ) : PoolPrint (
            L"Unknown Vendor v%d.%02d",
            gST->FirmwareRevision >> 16U,
            gST->FirmwareRevision & 0xFFFF
        );
    }

    /* Set Legacy Boot Type */
    FindLegacyBootType();

    /* Set Default Scan Pattern */
    (GlobalConfig.LegacyType == LEGACY_TYPE_MAC1)
        ? REFIT_CALL_3_WRAPPER(
            gBS->CopyMem, GlobalConfig.ScanFor,
            "ihebocm   ", NUM_SCAN_OPTIONS
        )
        : REFIT_CALL_3_WRAPPER(
            gBS->CopyMem, GlobalConfig.ScanFor,
            "ieom      ", NUM_SCAN_OPTIONS
        );

    /* Init Logging */
    // DA-TAG: Also on RELEASE builds as we need the timer
    //         - Without logging output on RELEASE builds
    InitBooterLog();

    #if REFIT_DEBUG > 0
    /* Enable Forced Native Logging */
    MY_NATIVELOGGER_SET;

    /* Start Logging */
    LOG_MSG("I N I T I A T E   B O O T S T R A P   S E Q U E N C E");
    LOG_MSG("\n");
    LOG_MSG(
        "Loading RefindPlus %s on %s Firmware",
        REFINDPLUS_VERSION, VendorInfo
    );
    LOG_MSG("\n");
    #endif

    /* Architecture */
    #if defined(EFIX64)
        ArchType = L"x86_64";
    #elif defined(EFI32)
        ArchType = L"x86_32";
    #elif defined(EFIAARCH64)
        ArchType = L"ARM_64";
    #else
        ArchType = LABEL_UNKNOWN;
    #endif

    #if REFIT_DEBUG > 0
    LOG_MSG("Arch/Type:- '%s'", ArchType);
    LOG_MSG("\n");
    #endif

    /* Toolchain */
    // Set FlagTag
    OurFlagTag = L" (Local)";

    // Set TypeTag
    #if defined(__APPLE__)
        OurTypeTag = L"macOS";
    #elif defined(__linux__)
        OurTypeTag = L"Linux";
    #elif defined(_WIN32)
        OurTypeTag = L"Windows";
    #elif defined(__DragonFly__)
        OurTypeTag = L"DragonFlyBSD";
    #elif defined(__MidnightBSD__)
        OurTypeTag = L"MidnightBSD";
    #elif defined(__FreeBSD__)
        OurTypeTag = L"FreeBSD";
    #elif defined(__OpenBSD__)
        OurTypeTag = L"OpenBSD";
    #elif defined(__NetBSD__)
        OurTypeTag = L"NetBSD";
    #else
        OurTypeTag = L"Other";
    #endif

    // Set ToolTag
    #if defined(__clang__)
        OurToolTag = L"CLANG";
        #if defined(__APPLE__)
            #if defined(__GNUC__)
                OurToolTag = L"XCODE";
            #endif
        #endif
    #elif defined(__GNUC__)
        OurToolTag = L"GCC";
    #else
        OurToolTag = L"OTHER";
    #endif

    #if REFIT_DEBUG > 0
    LOG_MSG(
        "Toolchain:- '%s/%s'%s",
        OurTypeTag, OurToolTag, OurFlagTag
    );
    LOG_MSG("\n");

    /* Build Engine */
    LOG_MSG("Made With:- ");
    #endif


    #if defined(__MAKEWITH_TIANO)
        ThisDevKit = L"TianoCore EDK II";
    #elif defined(__MAKEWITH_GNUEFI)
        ThisDevKit = L"GNU-EFI";
    #else
        ThisDevKit = L"Not-Known";
    #endif


    #if REFIT_DEBUG > 0
    LOG_MSG("%s", ThisDevKit);
    LOG_MSG("\n");

    /* TimeStamp */
    LOG_MSG(
        "Timestamp:- '%d-%02d-%02d %02d:%02d:%02d'",
        NowYear, NowMonth,
        NowDay, NowHour,
        NowMinute, NowSecond
    );
    #endif

    /* Run Secure Boot Update and Proceed Accordingly */
    MokProtocol = SecureBootSetup();

    /* Get Apple Framebuffer Count */
    AppleFramebuffers = egCountAppleFramebuffers();

    /* Vet EFI Version */
    EfiMajorVersion = (gST->Hdr.Revision >> 16U);
    WarnVersionEFI  = WarnRevisionUEFI = FALSE;
    if ((gBS->Hdr.Revision >> 16U) != EfiMajorVersion ||
        (gRT->Hdr.Revision >> 16U) != EfiMajorVersion
    ) {
        WarnVersionEFI = TRUE;
    }
    else {
        if ((gST->Hdr.Revision & 0xffff) != (gBS->Hdr.Revision & 0xffff) ||
            (gST->Hdr.Revision & 0xffff) != (gRT->Hdr.Revision & 0xffff) ||
            (gBS->Hdr.Revision & 0xffff) != (gRT->Hdr.Revision & 0xffff)
        ) {
            WarnRevisionUEFI = TRUE;
        }
    }

    #if REFIT_DEBUG > 0
    /* Log System Details */
    LogBasicInfo (MokProtocol);

    // First scan volumes by calling ScanVolumes() to find "SelfVolume",
    //    SelfVolume is required by LoadDrivers() and ReadConfig();
    // A second call is needed later to enumerate volumes as well as
    //    to register new filesystem(s) accessed by drivers.
    MY_MUTELOGGER_SET;
    #endif

    ScanVolumes();

    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;
    if (!SelfVolSet) {
        MsgStr = StrDuplicate (L"Could *NOT* Set Self Volume!!");
        ALT_LOG(1, LOG_STAR_HEAD_SEP, L"%s", MsgStr);
        LOG_MSG("** WARN: %s", MsgStr);
        MY_FREE_POOL(MsgStr);
    }
    else {
        StrSelfUUID = GuidAsString (&SelfVolume->VolUuid);
        StrSelfGUID = GuidAsString (&SelfVolume->PartGuid);
        LOG_MSG("INFO: Self-Volume Data:- '%s  :::  %s  :::  %s'", SelfVolume->VolName, StrSelfGUID, StrSelfUUID);
        LOG_MSG("%s      Program Filename:- '%s'", OffsetNext, (SelfBaseName != NULL) ? SelfBaseName : L"Not Set");
        LOG_MSG("%s      Install Location:- '%s'", OffsetNext, (SelfDirPath  != NULL) ? SelfDirPath  : L"Not Set");
        MY_FREE_POOL(StrSelfGUID);
        MY_FREE_POOL(StrSelfUUID);
    }
    LOG_MSG("\n\n");
    #endif

    /* Get/Set Config File */
    SetConfigFilename (ImageHandle);
    if (!FileExists (SelfDir, GlobalConfig.ConfigFilename)) {
        // Try default file
        GlobalConfig.ConfigFilename = L"config.conf";

        if (!FileExists (SelfDir, GlobalConfig.ConfigFilename)) {
            ConfigWarn = TRUE;

            #if REFIT_DEBUG > 0
            LOG_MSG("** WARN: Could not find RefindPlus configuration file:- 'config.conf'\n"            );
            LOG_MSG("%s       Trying the rEFInd configuration file instead:- 'refind.conf'\n", OffsetNext);
            LOG_MSG("%s       Please provide a 'config.conf' file to silence this warning \n", OffsetNext);
            LOG_MSG("%s       A 'refind.conf' file can be renamed as 'config.conf'        \n", OffsetNext);
            LOG_MSG("%s       NB: Will not contain all RefindPlus settings              \n\n", OffsetNext);
            #endif

            // Try upstream config file
            GlobalConfig.ConfigFilename = L"refind.conf";

            if (!FileExists (SelfDir, GlobalConfig.ConfigFilename)) {
                #if REFIT_DEBUG > 0
                LOG_MSG("** WARN: Could not find rEFInd configuration file:- 'refind.conf'\n"            );
                LOG_MSG("%s       RefindPlus will now be loaded with its default settings  \n\n", OffsetNext);
                #endif
            }
        }
    }

    /* Load Config Tokens */
    ReadConfig (GlobalConfig.ConfigFilename);

    /* Handle BadRam */
    Status = ManageBadRam (
        GlobalConfig.BadRamTagList,
        GlobalConfig.BadRamTagType,
        GlobalConfig.BadRamTagQwik
    );
    if (Status != EFI_SUCCESS &&
        Status != EFI_NOT_READY &&
        Status != EFI_NOT_STARTED &&
        Status != EFI_ALREADY_STARTED
    ) {
        WarnTagBadRAM = TRUE;
        ErrorTagBadRAM = PoolPrint (
            L"      Error Status:- '%r'", Status
        );
    }

    /* Set Some Convenience Variables */
    VarNoCheckAMFI     = GlobalConfig.DisableCheckAMFI    ;
    VarNoCheckCompat   = GlobalConfig.DisableCheckCompat  ;
    VarDisablePanicLog = GlobalConfig.DisableNvramPanicLog;

    /* Update Tool Scan Locations */
    // GlobalConfig.ToolLocations is 'SelfToolPath' as minimum
    AllToolLocations = StrDuplicate (GlobalConfig.ToolLocations);
    if (GlobalConfig.ToolLocationsExtra != NULL) {
        MergeUniqueItems (
            &AllToolLocations, GlobalConfig.ToolLocationsExtra, L','
        );
    }

    PointerSet = (
        GlobalConfig.EnableTouch ||
        GlobalConfig.EnableMouse
    );

    Status = CheckStatusOC();
    if (Status == EFI_ALREADY_STARTED) {
        WarnOC                      =  TRUE;
        GlobalConfig.NvramProtect   = FALSE;
        GlobalConfig.NvramProtectEx = FALSE;

        #if REFIT_DEBUG > 0
        LOG_MSG("** WARN: RefindPlus Chainload via OpenCore Detected\n");
        LOG_MSG("      1. Some Features *MAY NOT* Function As Expected");
        if (AppleFirmware || PointerSet) {
            LOG_MSG("\n");
            LOG_MSG("      2. ");
        }

        if (AppleFirmware) {
            LOG_MSG("The 'NvramProtect' Feature Has Been Disabled");
            if (PointerSet) {
                LOG_MSG("\n");
                LOG_MSG("      3. ");
            }
        }

        if (PointerSet) {
            LOG_MSG("RefindPlus Pointer Device Settings Are Ignored");
        }
        LOG_MSG("\n\n");
        #endif
    }

// DA-TAG: Limit to TianoCore
#ifdef __MAKEWITH_TIANO
    /* Unlock partitions if required */
    if (GlobalConfig.RansomDrives) {
        UninitRefitLib();
        OcUnblockUnmountedPartitions();
        ReinitRefitLib();
    }
#endif

    /* Init MainMenu */
    InitMainMenu();

    /* Adjust Default Menu Selection */
    AdjustDefaultSelection();

    #if REFIT_DEBUG > 0
    #define TAG_ITEM_A(Item) OffsetNext,  Item
    #define TAG_ITEM_B(Item) OffsetNext, (Item) ? L"YES"    : L"NO"
    #define TAG_ITEM_C(Item) OffsetNext, (Item) ? L"Active" : L"Inactive"

    LOG_MSG("L I S T   M I S C   S E T T I N G S");
    LOG_MSG("\n");
    LOG_MSG("INFO: RefitDBG:- '%d'",         REFIT_DEBUG                           );
    LOG_MSG("%s      LogLevel:- '%d'",       TAG_ITEM_A(LogLevelConfig            ));
    LOG_MSG("%s      ScanDelay:- '%d'",      TAG_ITEM_A(GlobalConfig.ScanDelay    ));
    LOG_MSG("%s      SyncNVram:- '%d'",      TAG_ITEM_A(GlobalConfig.SyncNVram    ));
    LOG_MSG("%s      TagBadRAM:- '%d'",      TAG_ITEM_A(GlobalConfig.BadRamTagType));
    LOG_MSG("%s      PreferUGA:- '%s'",      TAG_ITEM_B(GlobalConfig.PreferUGA    ));
    LOG_MSG("%s      ReloadGOP:- '%s'",      TAG_ITEM_B(GlobalConfig.ReloadGOP    ));
    LOG_MSG("%s      SyncTrust:- '%03d'",    TAG_ITEM_A(GlobalConfig.SyncTrust    ));
    LOG_MSG("%s      SyncAPFS:- '%s'",       TAG_ITEM_C(GlobalConfig.SyncAPFS     ));
    LOG_MSG("%s      HelpIcon:- '%s'",       TAG_ITEM_C(GlobalConfig.HelpIcon     ));
    LOG_MSG("%s      MacLegacy:- ",          OffsetNext                            );
    if (!AppleFirmware) {
        LOG_MSG("'Disabled'"                                                       );
    }
    else {
        LOG_MSG("'%s'", (GlobalConfig.LegacySync) ? L"Active" : L"Inactive"        );
    }

    LOG_MSG("%s      CheckDXE:- '%s'",       TAG_ITEM_C(GlobalConfig.RescanDXE    ));
    LOG_MSG("%s      TextOnly:- ",           OffsetNext                            );
    if (ForceTextOnly) {
        LOG_MSG("'Forced'"                                                         );
    }
    else {
        LOG_MSG("'%s'", (GlobalConfig.TextOnly) ? L"Active" : L"Inactive"          );
    }

    LOG_MSG("%s      DirectGOP:- '%s'",      TAG_ITEM_C(GlobalConfig.DirectGOP    ));
    LOG_MSG("%s      ScanAllESP:- '%s'",     TAG_ITEM_C(GlobalConfig.ScanAllESP   ));
    LOG_MSG("%s      DirectBoot:- '%s'",     TAG_ITEM_C(GlobalConfig.DirectBoot   ));
    LOG_MSG("%s      ProtectNvram:- ",       OffsetNext                            );
    if (!AppleFirmware || RunningOC) {
        if (!AppleFirmware) {
            LOG_MSG("'Disabled'"                                                   );
        }
        else {
            LOG_MSG("'Disabled ... OpenCore Chainload'"                            );
        }
    }
    else {
        LOG_MSG("'%s'", (GlobalConfig.NvramProtect) ? L"Active" : L"Inactive"      );
    }

    LOG_MSG("%s      ExitLogoClear:- '%s'",  TAG_ITEM_C(GlobalConfig.BootLogoClear));
    LOG_MSG("%s      ExitLogoScale:- '%s'",  TAG_ITEM_C(GlobalConfig.BootLogoScale));
    LOG_MSG("%s      RansomDrives:- ",       OffsetNext                            );
    if (AppleFirmware) {
        LOG_MSG("'Disabled'"                                                       );
    }
    else {
        LOG_MSG("'%s'", (GlobalConfig.RansomDrives) ? L"Active" : L"Inactive"      );
    }

    LOG_MSG(
        "%s      TransientBoot:- '%s'",
        OffsetNext,
        (GlobalConfig.TransientBoot) ? L"Active" : L"Inactive"
    );

    LOG_MSG("%s      NvramProtectEx:- ",      OffsetNext                           );
    if (!AppleFirmware || RunningOC) {
        if (!AppleFirmware) {
            LOG_MSG("'Disabled'"                                                   );
        }
        else {
            LOG_MSG("'Disabled ... OpenCore Chainload'"                            );
        }
    }
    else {
        LOG_MSG("'%s'", (GlobalConfig.NvramProtectEx) ? L"Active" : L"Inactive"    );
    }

    LOG_MSG("%s      FollowSymlinks:- ",      OffsetNext                           );
    if (GlobalConfig.FollowSymlinks == NULL ||
        MyStriCmp (SYM_TAG_OFF, GlobalConfig.FollowSymlinks)
    ) {
        LOG_MSG("'Inactive'"                                                       );
    }
    else {
        LOG_MSG("'Active'"                                                         );
    }
    LOG_MSG("\n\n");

    // DA-TAG: Prime Status for SupplyUEFI
    //         Here to accomodate GNU-EFI
    Status = EFI_NOT_STARTED;
    #endif

    #ifdef __MAKEWITH_TIANO
    // DA-TAG: Limit to TianoCore
    if (GlobalConfig.SupplyUEFI) {
        Status = AmendSysTable();
    }
    #endif

    #if REFIT_DEBUG > 0
    LOG_MSG("C O M M E N C E   B A S E   S U P P O R T");
    LOG_MSG("\n");
    LOG_MSG("INFO: Supply Support:- 'UEFI  :  %r'", Status);

    // DA-TAG: Prime Status for SupplyNVME
    //         Here to accomodate GNU-EFI
    Status = EFI_NOT_STARTED;
    #endif

    #ifdef __MAKEWITH_TIANO
    // DA-TAG: Limit to TianoCore
    if (GlobalConfig.SupplyNVME) {
        Status = (
            !SecureFlag
        ) ? NvmExpressLoad (
            ImageHandle, SystemTable
        ) : EFI_NOT_READY;
    }
    #endif

    #if REFIT_DEBUG > 0
    LOG_MSG("%s      Supply Support:- 'NVME  :  %r'", OffsetNext, Status);
    LOG_MSG("\n\n");
    #endif

    /* Record CSM Type */
    switch (GlobalConfig.LegacyType) {
        case LEGACY_TYPE_MAC1: FlagCSM = StrDuplicate (L"Apple-Style on Mac"); break;
        case LEGACY_TYPE_MAC2: FlagCSM = StrDuplicate (L"UEFI-Style on Mac" ); break;
        case LEGACY_TYPE_MAC3: FlagCSM = StrDuplicate (L"None on Cat3 Mac"  ); break;
        case LEGACY_TYPE_MAC8: FlagCSM = StrDuplicate (L"Assumed on Mac"    ); break;
        case LEGACY_TYPE_MAC9: FlagCSM = StrDuplicate (L"Broken on Mac"     ); break;
        case LEGACY_TYPE_UEFI: FlagCSM = StrDuplicate (L"UEFI-Style"        ); break;
        default:               FlagCSM = StrDuplicate (L"Absent"            ); break;
    }

    #if REFIT_DEBUG > 0
    LOG_MSG("INFO: Legacy BIOS Boot Support:- '%s'", FlagCSM);
    #endif

    /* Regularise CSM Flag */
    switch (GlobalConfig.LegacyType) {
        case LEGACY_TYPE_MAC8: GlobalConfig.LegacyType = LEGACY_TYPE_MAC1; break;
        case LEGACY_TYPE_MAC9: GlobalConfig.LegacyType = LEGACY_TYPE_NONE; break;
        default:                                                           break;
    }

    // Load Drivers
    LoadDrivers();

    #if REFIT_DEBUG > 0
    // DA-TAG: Prime Status for SupplyAPFS
    //         Here to accomodate GNU-EFI/Others
    Status = EFI_NOT_STARTED;
    #endif

    #ifdef __MAKEWITH_TIANO
    // DA-TAG: Limit to TianoCore
    if (GlobalConfig.SupplyAPFS) {
        Status = RefitApfsConnectDevices();
    }
    #endif

    #if REFIT_DEBUG > 0
    LOG_MSG("\n\n");
    LOG_MSG("C O N C L U D E   B A S E   S U P P O R T");
    LOG_MSG("\n");
    LOG_MSG("INFO: Supply Support:- 'APFS  :  %r'", Status);
    #endif

    // Second call to ScanVolumes() to enumerate volumes and
    //   register any new filesystem(s) accessed by drivers.
    #if REFIT_DEBUG > 1
    ThislogLevel  = GlobalConfig.LogLevel;
    TempLevelFlip = FALSE;
    if (ThislogLevel > LOGLEVELMAX) {
        GlobalConfig.LogLevel = LOGLEVELMAX;
        TempLevelFlip = TRUE;
    }
    #endif
    ScanVolumes();
    #if REFIT_DEBUG > 1
    if (TempLevelFlip) {
        GlobalConfig.LogLevel = ThislogLevel;
        TempLevelFlip = FALSE;
    }
    #endif

    if (GlobalConfig.SpoofOSXVersion != NULL &&
        GlobalConfig.SpoofOSXVersion[0] != L'\0'
    ) {
        Status = SetAppleOSInfo();

        #if REFIT_DEBUG > 0
        LOG_MSG("INFO: Spoof Mac OS Version ... %r", Status);
        LOG_MSG("\n\n");
        #endif
    }

    /* Validate DirectBoot */
    if (GlobalConfig.DirectBoot) {
        // Override ScreensaverTime
        if (GlobalConfig.ScreensaverTime != 0) {
            GlobalConfig.ScreensaverTime = 300;
        }

        if (SecureBootFailure || WarnMissingQVInfo) {
            // Override DirectBoot if warning
            // is needed for ALL build targets
            OverrideSB                     = TRUE;
            GlobalConfig.ContinueOnWarning = TRUE;
        }

        #if REFIT_DEBUG > 0
        if (ConfigWarn) {
            // Override DirectBoot if warning
            // is needed for DBG or NPT builds
            OverrideSB                     = TRUE;
            GlobalConfig.ContinueOnWarning = TRUE;
        }

        LOG_MSG("C O N F I R M   D I R E C T   B O O T");
        if (OverrideSB) {
            LOG_MSG("\n");
            LOG_MSG("Load Error or Warning Present");
        }
        #endif

        if (!OverrideSB) {
            Status = REFIT_CALL_2_WRAPPER(
                gST->ConIn->ReadKeyStroke,
                gST->ConIn, &key
            );
            if (!EFI_ERROR(Status)) {
                if (key.ScanCode    == SCAN_ESC    ||
                    key.UnicodeChar == CHAR_BACKSPACE
                ) {
                    OverrideSB = TRUE;
                    MainMenu->TimeoutSeconds = 0;
                }
            }

            #if REFIT_DEBUG > 0
            LOG_MSG("\n");
            LOG_MSG("Read Buffered Keystrokes ... %r", Status);
            #endif
        }

        // DA-TAG: Do not merge with block above
        if (OverrideSB) {
            BlockRescan = TRUE;
            GlobalConfig.Timeout = 0;
            GlobalConfig.DirectBoot = FALSE;

            #if REFIT_DEBUG > 0
            MsgStr = StrDuplicate (L"Override");
            #endif
        }
        else {
            #if REFIT_DEBUG > 0
            MsgStr = StrDuplicate (L"Maintain");
            #endif

            GlobalConfig.TextOnly = TRUE;
        }

        #if REFIT_DEBUG > 0
        LOG_MSG("%s - %s 'DirectBoot'", OffsetNext, MsgStr);
        LOG_MSG("\n\n");
        MY_FREE_POOL(MsgStr);
        #endif
    } // if GlobalConfig.DirectBoot

    #if REFIT_DEBUG > 0
    MsgStr = StrDuplicate (
        L"E N A B L E   S C R E E N   O U T P U T"
    );
    ALT_LOG(1, LOG_LINE_SEPARATOR, L"%s", MsgStr);
    LOG_MSG("%s", MsgStr);
    LOG_MSG("\n");
    MY_FREE_POOL(MsgStr);
    #endif

    InitScreen();

    // Disable the EFI watchdog timer
    REFIT_CALL_4_WRAPPER(
        gBS->SetWatchdogTimer, 0x0000,
        0x0000, 0x0000, NULL
    );

    // Further bootstrap (now with config available)
    SetupScreen();

    ForceContinue = (
        GlobalConfig.ContinueOnWarning
    ) ? FALSE : TRUE;
    GlobalConfig.ContinueOnWarning = TRUE;
    WarnIfLegacyProblems();
    GlobalConfig.ContinueOnWarning = !ForceContinue;
    ForceContinue = FALSE;

    #if REFIT_DEBUG > 0
    /* Disable Forced Native Logging */
    MY_NATIVELOGGER_OFF;
    #endif

    // Apply Scan Delay if set
    if (GlobalConfig.ScanDelay > 0) {
        MsgStr = StrDuplicate (
            L"Paused for Scan Delay"
        );

        Trigger = 3;
        if (GlobalConfig.ScanDelay > Trigger) {
            PartMsg = PoolPrint (
                L"%s ... Please Wait",
                MsgStr
            );
            egDisplayMessage (
                PartMsg, &BGColorBase,
                CENTER, 0, NULL
            );

            MY_FREE_POOL(PartMsg);
        }

        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_THREE_STAR_SEP, L"Scan Delay");
        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
        LOG_MSG("%s:", MsgStr);
        LOG_MSG("\n");
        #endif

        MY_FREE_POOL(MsgStr);

        for (i = 0; i < GlobalConfig.ScanDelay; ++i) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_THREE_STAR_MID, L"Loading Paused for 1 Second");
            #endif

            // Wait 1 second
            // DA-TAG: 100 Loops == 1 Sec
            RefitStall (100);
        }

        #if REFIT_DEBUG > 0
        MsgStr = PoolPrint (
            L"Resuming After a %d Second Pause", i
        );
        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
        LOG_MSG("  - %s", MsgStr);
        LOG_MSG("\n");
        MY_FREE_POOL(MsgStr);
        #endif

        if (GlobalConfig.ScanDelay > Trigger) {
            BltClearScreen (TRUE);
        }
    }

    // Continue Bootstrap
    ScanForBootloaders();
    ScanForTools();

    if (GlobalConfig.ShutdownAfterTimeout) {
        MainMenu->TimeoutText = StrDuplicate (L"Shutdown");
    }

    // Show Inconsistent UEFI 2.x Implementation Warning
    #if REFIT_DEBUG > 0
    if (!SecureBootFailure && WarnMissingQVInfo) {
        SwitchToText (FALSE);

        LOG_MSG("D I S P L A Y   U S E R   N O T I C E");
        MsgStr = StrDuplicate (
            L"Inconsistent UEFI 2.x Implementation"
        );
        ALT_LOG(1, LOG_LINE_THIN_SEP, L"Display %s Warning", MsgStr);
        LOG_MSG("\n");
        LOG_MSG("INFO: User Warning:- '%s'", MsgStr);
        MY_FREE_POOL(MsgStr);

        ForceContinue = (
            GlobalConfig.ContinueOnWarning
        ) ? FALSE : TRUE;
        GlobalConfig.ContinueOnWarning = TRUE;
        MY_MUTELOGGER_SET;
        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_ERROR
        );
        PrintUglyText (L"                                                          ", NEXTLINE);
        PrintUglyText (L"           Inconsistent UEFI 2.x Implementation           ", NEXTLINE);
        PrintUglyText (L"                                                          ", NEXTLINE);

        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_BASIC
        );
        PrintUglyText (L"                                                          ", NEXTLINE);
        PrintUglyText (L"            Program Behaviour *IS NOT* Defined            ", NEXTLINE);
        PrintUglyText (L"                                                          ", NEXTLINE);
        PrintUglyText (L"  -- This Notice *IS NOT* Displayed by the 'REL' File --  ", NEXTLINE);
        PrintUglyText (L"                                                          ", NEXTLINE);
        PauseForKey();
        MY_MUTELOGGER_OFF;
        GlobalConfig.ContinueOnWarning = !ForceContinue;
        ForceContinue = FALSE;

        MsgStr = StrDuplicate (L"Warning Acknowledged or Timed Out");
        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        LOG_MSG("%s      %s ...", OffsetNext, MsgStr);
        MY_FREE_POOL(MsgStr);

        if (AllowGraphicsMode) {
            LOG_MSG("Restore Graphics Mode");
            LOG_MSG("\n\n");

            GraphicsScreenDirty = TRUE;
            SwitchToGraphicsAndClear (TRUE);
        }
        else {
            LOG_MSG("Proceeding");
            LOG_MSG("\n\n");

            BltClearScreen (FALSE);
        }

        // Wait 1 second
        // DA-TAG: 100 Loops == 1 Sec
        RefitStall (100);
    } // if WarnMissingQVInfo
    #endif

    // Show Config Mismatch Warning
    // DA-TAG: Separate REFIT_DEBUG sections for flexibility
    #if REFIT_DEBUG > 0
    if (!SecureBootFailure && ConfigWarn) {
        SwitchToText (FALSE);

        LOG_MSG("D I S P L A Y   U S E R   N O T I C E");
        MsgStr = StrDuplicate (L"Missing Config File");
        ALT_LOG(1, LOG_LINE_THIN_SEP, L"Display '%s' Warning", MsgStr);
        LOG_MSG("\n");
        LOG_MSG("INFO: User Warning:- '%s'", MsgStr);
        MY_FREE_POOL(MsgStr);

        ForceContinue = (
            GlobalConfig.ContinueOnWarning
        ) ? FALSE : TRUE;
        GlobalConfig.ContinueOnWarning = TRUE;
        MY_MUTELOGGER_SET;
        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_ERROR
        );
        PrintUglyText (L"                                                          ", NEXTLINE);
        PrintUglyText (L"      Could not find a RefindPlus 'config.conf' file      ", NEXTLINE);
        PrintUglyText (L"    Trying to load a rEFInd 'refind.conf' file instead    ", NEXTLINE);
        PrintUglyText (L"                                                          ", NEXTLINE);

        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_BASIC
        );
        PrintUglyText (L"                                                          ", NEXTLINE);
        PrintUglyText (L"    Provide a config.conf file to silence this warning    ", NEXTLINE);
        PrintUglyText (L"     You can rename a refind.conf file as config.conf     ", NEXTLINE);
        PrintUglyText (L" * Will not contain all RefindPlus configuration tokens * ", NEXTLINE);
        PrintUglyText (L"                                                          ", NEXTLINE);
        PrintUglyText (L"  -- This Notice *IS NOT* Displayed by the 'REL' File --  ", NEXTLINE);
        PrintUglyText (L"                                                          ", NEXTLINE);
        PauseForKey();
        MY_MUTELOGGER_OFF;
        GlobalConfig.ContinueOnWarning = !ForceContinue;
        ForceContinue = FALSE;

        MsgStr = StrDuplicate (L"Warning Acknowledged or Timed Out");
        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        LOG_MSG("%s      %s ...", OffsetNext, MsgStr);
        MY_FREE_POOL(MsgStr);

        if (AllowGraphicsMode) {
            LOG_MSG("Restore Graphics Mode");
            LOG_MSG("\n\n");

            GraphicsScreenDirty = TRUE;
            SwitchToGraphicsAndClear (TRUE);
        }
        else {
            LOG_MSG("Proceeding");
            LOG_MSG("\n\n");

            BltClearScreen (FALSE);
        }

        // Wait 0.25 second
        // DA-TAG: 100 Loops == 1 Sec
        RefitStall (25);
    } // if ConfigWarn
    #endif

    // Show Secure Boot Failure Notice
    if (SecureBootFailure) {
        SwitchToText (FALSE);

        #if REFIT_DEBUG > 0
        LOG_MSG("D I S P L A Y   U S E R   N O T I C E");
        MsgStr = StrDuplicate (
            L"Secure Boot Failure"
        );
        ALT_LOG(1, LOG_LINE_THIN_SEP, L"Display %s Warning", MsgStr);
        LOG_MSG("\n");
        LOG_MSG("INFO: User Warning:- '%s'", MsgStr);
        MY_FREE_POOL(MsgStr);
        #endif

        ForceContinue = (
            GlobalConfig.ContinueOnWarning
        ) ? FALSE : TRUE;
        GlobalConfig.ContinueOnWarning = TRUE;
        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_SET;
        #endif
        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_ERROR
        );
        PrintUglyText (L"                                                          ", NEXTLINE);
        PrintUglyText (L"            Secure Boot Configuration Failure             ", NEXTLINE);
        PrintUglyText (L"                                                          ", NEXTLINE);

        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_BASIC
        );
        PrintUglyText (L"                                                          ", NEXTLINE);
        PrintUglyText (L"            Program Behaviour *IS NOT* Defined            ", NEXTLINE);
        PrintUglyText (L"                                                          ", NEXTLINE);
        PauseForKey();
        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_OFF;
        #endif
        GlobalConfig.ContinueOnWarning = !ForceContinue;
        ForceContinue = FALSE;

        #if REFIT_DEBUG > 0
        MsgStr = StrDuplicate (L"Warning Acknowledged or Timed Out");
        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        LOG_MSG("%s      %s ...", OffsetNext, MsgStr);
        MY_FREE_POOL(MsgStr);
        #endif

        if (AllowGraphicsMode) {
            LOG_MSG("Restore Graphics Mode");
            LOG_MSG("\n\n");

            GraphicsScreenDirty = TRUE;
            SwitchToGraphicsAndClear (TRUE);
        }
        else {
            LOG_MSG("Proceeding");
            LOG_MSG("\n\n");

            BltClearScreen (FALSE);
        }

        // Wait 1 second
        // DA-TAG: 100 Loops == 1 Sec
        RefitStall (100);
    } // if SecureBootFailure

    // Show OC Chainload Warning
    #if REFIT_DEBUG > 0
    if (WarnOC) {
        SwitchToText (FALSE);

        LOG_MSG("D I S P L A Y   U S E R   N O T I C E");
        MsgStr = StrDuplicate (
            L"Chainloaded via OpenCore"
        );
        ALT_LOG(1, LOG_LINE_THIN_SEP, L"Display '%s' Warning", MsgStr);
        LOG_MSG("\n");
        LOG_MSG("INFO: User Warning:- '%s'", MsgStr);
        MY_FREE_POOL(MsgStr);

        ForceContinue = (
            GlobalConfig.ContinueOnWarning
        ) ? FALSE : TRUE;
        GlobalConfig.ContinueOnWarning = TRUE;
        MY_MUTELOGGER_SET;
        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_ERROR
        );
        PrintUglyText (L"                                                          ", NEXTLINE);
        PrintUglyText (L"        RefindPlus Chainload via OpenCore Detected        ", NEXTLINE);
        PrintUglyText (L"                                                          ", NEXTLINE);

        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_BASIC
        );
        PrintUglyText (L"    - Some Features *MAY NOT* Function as Expected        ", NEXTLINE);
        if (AppleFirmware) {
            PrintUglyText (L"    - The 'NvramProtect' Feature Has Been Disabled        ", NEXTLINE);
        }
        if (PointerSet) {
            PrintUglyText (L"    - RefindPlus Pointer Device Settings are Ignored      ", NEXTLINE);
        }
        PrintUglyText (L"                                                          ", NEXTLINE);
        PauseForKey();
        MY_MUTELOGGER_OFF;
        GlobalConfig.ContinueOnWarning = !ForceContinue;
        ForceContinue = FALSE;

        MsgStr = StrDuplicate (
            L"Warning Acknowledged or Timed Out"
        );
        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        LOG_MSG("%s      %s ...", OffsetNext, MsgStr);
        MY_FREE_POOL(MsgStr);

        if (AllowGraphicsMode) {
            LOG_MSG("Restore Graphics Mode");
            LOG_MSG("\n\n");

            GraphicsScreenDirty = TRUE;
            SwitchToGraphicsAndClear (TRUE);
        }
        else {
            LOG_MSG("Proceeding");
            LOG_MSG("\n\n");

            BltClearScreen (FALSE);
        }

        // Wait 0.25 second
        // DA-TAG: 100 Loops == 1 Sec
        RefitStall (25);
    } // if WarnOC
    #endif

    // Show TagBadRAM Error
    if (WarnTagBadRAM) {
        SwitchToText (FALSE);

        #if REFIT_DEBUG > 0
        LOG_MSG("D I S P L A Y   U S E R   N O T I C E");
        MsgStr = StrDuplicate (L"Tag Bad RAM Error");
        ALT_LOG(1, LOG_LINE_THIN_SEP, L"Display %s Warning", MsgStr);
        LOG_MSG("\n");
        LOG_MSG("INFO: User Warning:- '%s'", MsgStr);
        LOG_MSG("%s%s", OffsetNext, ErrorTagBadRAM);
        MY_FREE_POOL(MsgStr);
        #endif

        ForceContinue = (
            GlobalConfig.ContinueOnWarning
        ) ? FALSE : TRUE;
        GlobalConfig.ContinueOnWarning = TRUE;
        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_SET;
        #endif
        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_ERROR
        );
        PrintUglyText (L"                                                      ", NEXTLINE);
        PrintUglyText (L"                  Bad RAM Tag Error                   ", NEXTLINE);

        REFIT_CALL_2_WRAPPER(
            gST->ConOut->SetAttribute,
            gST->ConOut, ATTR_BASIC
        );
        PrintUglyText (L"      Could Not Tag Some or All Target Addresses      ", NEXTLINE);
        PrintUglyText (ErrorTagBadRAM,                                            NEXTLINE);
        PrintUglyText (L"                                                      ", NEXTLINE);
        #if REFIT_DEBUG > 0
        PrintUglyText (L"              See Debug Log for Details               ", NEXTLINE);
        #else
        PrintUglyText (L"         Run 'DBG' File For Debug Log Output          ", NEXTLINE);
        #endif
        PrintUglyText (L"                                                      ", NEXTLINE);
        PauseForKey();
        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_OFF;
        #endif
        GlobalConfig.ContinueOnWarning = !ForceContinue;
        ForceContinue = FALSE;

        MY_FREE_POOL(ErrorTagBadRAM);

        #if REFIT_DEBUG > 0
        MsgStr = StrDuplicate (L"Warning Acknowledged or Timed Out");
        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        LOG_MSG("%s      %s ...", OffsetNext, MsgStr);
        MY_FREE_POOL(MsgStr);
        #endif

        if (AllowGraphicsMode) {
            LOG_MSG("Restore Graphics Mode");
            LOG_MSG("\n\n");

            GraphicsScreenDirty = TRUE;
            SwitchToGraphicsAndClear (TRUE);
        }
        else {
            LOG_MSG("Proceeding");
            LOG_MSG("\n\n");

            BltClearScreen (FALSE);
        }

        // Wait 1 second
        // DA-TAG: 100 Loops == 1 Sec
        RefitStall (100);
    } // if WarnTagBadRAM

    // Set CSR if required
    AlignCSR();

    // Init Pointers
    pdInitialize();

    SelectionName = (
        GlobalConfig.DefaultSelection == NULL
    ) ? GlobalConfig.DefaultSelection : StrDuplicate (
        GlobalConfig.DefaultSelection
    );

    MainLoopRunning =  TRUE;
    while (MainLoopRunning) {
        // Reset Misc
        TypeStr         =  NULL;
        FilePath        =  NULL;
        ChosenOption    =  NULL;
        OurLoaderEntry  =  NULL;
        IsBoot          = FALSE;
        FoundTool       = FALSE;
        RunOurTool      = FALSE;
        OverrideSB      = FALSE;
        SubScreenBoot   = FALSE;
        KeepTrustChain  = FALSE;
        SkipTrustChain  = FALSE;
        NvramGuardFlag  = FALSE;

        MY_FREE_POOL(FilePath);

        MenuExit = RunMainMenu (
            MainMenu,
            &SelectionName,
            &ChosenOption
        );

        // The ESC key triggers a rescan ... if allowed
        if (MenuExit == MENU_EXIT_ESCAPE  ||
            MenuExit == MENU_EXIT_SHOWSCREEN
        ) {
            // Flag at least one loop done
            OneMainLoop = TRUE;

            #if REFIT_DEBUG > 0
            LOG_MSG("Received User Input:");
            if (MenuExit == MENU_EXIT_ESCAPE) {
                TypeStr = L"Escape Key Pressed";
            }
            else {
                TypeStr = L"Key Press Detected";
            }
            LOG_MSG("%s  - Rescan All ... %s", OffsetNext, TypeStr);
            LOG_MSG("\n\n");
            #endif

            if (GlobalConfig.DirectBoot) {
                OverrideSB = TRUE;
            }

            RescanAll (TRUE);

            continue;
        }
        BlockRescan = FALSE;

        // Ignore MenuExit if FlushFailedTag is set and not previously reset
        if (FlushFailedTag && !FlushFailReset) {
            // Flag at least one loop done
            OneMainLoop = TRUE;

            #if REFIT_DEBUG > 0
            TypeStr = L"FlushFailedTag is Set ... Ignore MenuExit";
            ALT_LOG(1, LOG_STAR_SEPARATOR, L"%s", TypeStr);
            LOG_MSG("INFO: %s", TypeStr);
            LOG_MSG("\n\n");
            #endif

            FlushFailedTag = FALSE;
            FlushFailReset = TRUE;

            continue;
        }

        if (MenuExit == MENU_EXIT_TIMEOUT &&
            GlobalConfig.ShutdownAfterTimeout
        ) {
            ChosenOption->Tag = TAG_SHUTDOWN;
        }

        // Stop Nvram Filter
        SetNvramGuard (SystemTable, FALSE);

        switch (ChosenOption->Tag) {
            case TAG_MOK:
            case TAG_SHELL:
            case TAG_GDISK:
            case TAG_GPTSYNC:
            case TAG_MEMTEST:
            case TAG_NETBOOT:
            case TAG_FWUPDATE:
            case TAG_RECOVERY_MAC:
            case TAG_RECOVERY_WIN:
                PrepToolMenu (ChosenOption->Tag);

            break;
            case TAG_LOADER:   // Boot OS via *.efi File
                OurLoaderEntry = (LOADER_ENTRY *) ChosenOption;
                FoundVentoy    = FALSE;
                EntryVol       = OurLoaderEntry->Volume;
                EntryTitle     = OurLoaderEntry->Title;
                EntryPath      = OurLoaderEntry->LoaderPath;

                if (!IsStriStr (EntryTitle, L"Mac OS") &&
                    !IsStriStr (EntryTitle, L"Install") &&
                    IsStriStr (EntryPath, L"System\\Library\\CoreServices")
                ) {
                    // Fix undetected 'Mac OS'
                    EntryTitle = (
                        IsStriStr (EntryVol->VolName, L"PreBoot")
                    ) ? L"Mac OS" : L"RefindPlus";
                }

                if (IsStriStr (EntryPath, L"EFI\\Microsoft\\Boot")) {
                    // Fix undetected Windows
                    OurLoaderEntry->OSType = 'W';
                    EntryTitle = L"Windows (UEFI)";
                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_WINDOWS
                        );
                    }
                }

                FoundInstallerMac = (
                    IsStriStr (EntryTitle, L"Install OS X") ||
                    IsStriStr (EntryTitle, L"OS X Install")
                ) || (
                    IsStriStr (EntryTitle, L"Install macOS") ||
                    IsStriStr (EntryTitle, L"macOS Install")
                ) || (
                    IsStriStr (EntryTitle, L"Install Mac OS") ||
                    IsStriStr (EntryTitle, L"Mac OS Install")
                ) || (
                    IsStriStr (EntryTitle, L"com.apple.install")
                ) || (
                    IsStriStr (EntryPath, L"Install OS X") ||
                    IsStriStr (EntryPath, L"OS X Install")
                ) || (
                    IsStriStr (EntryPath, L"Install macOS") ||
                    IsStriStr (EntryPath, L"macOS Install")
                ) || (
                    IsStriStr (EntryPath, L"Install Mac OS") ||
                    IsStriStr (EntryPath, L"Mac OS Install")
                ) || (
                    IsStriStr (EntryPath, L"com.apple.install")
                ) || (
                    IsStriStr (EntryVol->VolName, L"Install OS X") ||
                    IsStriStr (EntryVol->VolName, L"OS X Install")
                ) || (
                    IsStriStr (EntryVol->VolName, L"Install macOS") ||
                    IsStriStr (EntryVol->VolName, L"macOS Install")
                ) || (
                    IsStriStr (EntryVol->VolName, L"Install Mac OS") ||
                    IsStriStr (EntryVol->VolName, L"Mac OS Install")
                ) || (
                    IsStriStr (EntryVol->VolName, L"com.apple.install")
                );

                if (FoundInstallerMac) {
                    #if REFIT_DEBUG > 0
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );
                    MsgStr = StrDuplicate (L"Load Mac OS Installer");
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    LOG_MSG("%s  - %s%s '%s'",
                        OffsetNext,
                        MsgStr,
                        (
                            EntryVol->VolName != NULL
                        ) ? L" from" : L":-",
                        (
                            EntryVol->VolName != NULL
                        ) ? EntryVol->VolName : EntryPath
                    );
                    MY_FREE_POOL(MsgStr);
                    #endif

                    RunMacBootSupportFuncs (SelectionName);

                    SkipTrustChain = TRUE;
                    if (GlobalConfig.SyncTrust & ENFORCE_TRUST_MACOS) {
                        KeepTrustChain = TRUE;
                    }

                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_OSX
                        );
                    }
                }
                else if (
                    // DA_TAG: Handle OpenCore Early
                    //         To manage validity issues
                    OurLoaderEntry->OSType == 'O'                             ||
                    (SubScreenBoot && IsStriStr (SelectionName, L"OpenCore")) ||
                    IsStriStr (EntryTitle,                      L"OpenCore")  ||
                    IsStriStr (EntryPath,                       L"\\OC_"   )  ||
                    IsStriStr (EntryPath,                       L"\\OC\\"  )  ||
                    IsStriStr (EntryPath,                     L"\\OpenCore")
                ) {
                    #if REFIT_DEBUG > 0
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG(
                        "Received %sUser Input:",
                        (RunningOC) ? L"*INVALID* " : L""
                    );
                    MsgStr = PoolPrint (
                        L"Load %sInstance: OpenCore",
                        (RunningOC) ? L"*INVALID* " : L""
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    LOG_MSG(
                        "%s  - %s:- '%s'",
                        OffsetNext, MsgStr, EntryPath
                    );
                    MY_FREE_POOL(MsgStr);
                    #endif

                    if (RunningOC) {
                        #if REFIT_DEBUG > 0
                        LOG_MSG("\n");
                        LOG_MSG("Rejected *INVALID* User Input");
                        LOG_MSG("\n\n");
                        #endif

                        egDisplayMessage (
                            L"OpenCore Load Attempt is *INVALID* ... Already Started",
                            &BGColorWarn, CENTER, 4, L"PauseSeconds"
                        );
                        break;
                    }

                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_OPENCORE
                        );
                    }

                    // Sync nvRAM
                    RunNVramSync (SelectionName, FALSE);

                    SkipTrustChain = TRUE;
                    if (GlobalConfig.SyncTrust & ENFORCE_TRUST_OPENCORE) {
                        KeepTrustChain = TRUE;
                    }
                }
                else if (
                    OurLoaderEntry->OSType == 'M' ||
                    (
                        SubScreenBoot &&
                        (
                            IsStriStr (SelectionName, L"macOS") ||
                            IsStriStr (SelectionName, L"Mac OS")
                        )
                    ) || (
                        IsStriStr (EntryTitle, L"macOS") ||
                        IsStriStr (EntryTitle, L"Mac OS")
                    )
                ) {
                    #if REFIT_DEBUG > 0
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", SelectionName);
                    LOG_MSG("%s  - %s", OffsetNext, SelectionName);
                    #endif

                    RunMacBootSupportFuncs (SelectionName);

                    SkipTrustChain = TRUE;
                    if (GlobalConfig.SyncTrust & ENFORCE_TRUST_MACOS) {
                        KeepTrustChain = TRUE;
                    }

                    if (GlobalConfig.NvramProtectEx) {
                        // Flag Nvram Guard
                        NvramGuardFlag = TRUE;
                    }

                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_OSX
                        );
                    }
                }
                else if (
                    OurLoaderEntry->OSType == 'W'                            ||
                    (SubScreenBoot && IsStriStr (SelectionName, L"Windows")) ||
                    IsStriStr (EntryTitle,                      L"Windows")
                ) {
                    #if REFIT_DEBUG > 0
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", SelectionName);
                    LOG_MSG("%s  - %s", OffsetNext, SelectionName);

                    MsgStr = PoolPrint (
                        L"NVram Filter:- '%s'",
                        (GlobalConfig.NvramProtect)
                            ? L"Active"
                            : (
                                AppleFirmware
                            ) ? L"Inactive" : L"Disabled"
                    );
                    LOG_MSG("%s    * %s", OffsetNext, MsgStr);
                    MY_FREE_POOL(MsgStr);
                    #endif

                    SkipTrustChain = TRUE;
                    if (!AppleFirmware) {
                        if (GlobalConfig.SyncTrust & ENFORCE_TRUST_WINDOWS) {
                            KeepTrustChain = TRUE;
                        }
                    }

                    // Flag Nvram Guard
                    NvramGuardFlag = TRUE;

                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_WINDOWS
                        );
                    }
                }
                else if (
                    OurLoaderEntry->OSType == 'G'                         ||
                    (SubScreenBoot && IsStriStr (SelectionName, L"Grub")) ||
                    IsStriStr (EntryTitle,                      L"Grub")
                ) {
                    #if REFIT_DEBUG > 0
                    MsgStr = StrDuplicate (
                        L"Load Instance: Linux (Grub)"
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );
                    LOG_MSG(
                        "%s  - %s:- '%s'",
                        OffsetNext, MsgStr, EntryPath
                    );

                    MY_FREE_POOL(MsgStr);
                    #endif

                    SkipTrustChain = TRUE;
                    if (GlobalConfig.SyncTrust & ENFORCE_TRUST_LINUX) {
                        KeepTrustChain = TRUE;
                    }

                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_GRUB
                        );
                    }
                }
                else if (
                    OurLoaderEntry->OSType == 'S'                              ||
                    (SubScreenBoot && IsStriStr (SelectionName, L"SystemD"))   ||
                    IsStriStr (EntryTitle,                      L"SystemD")    ||
                    (SubScreenBoot && IsStriStr (SelectionName, L"GummiBoot")) ||
                    IsStriStr (EntryTitle,                      L"GummiBoot")
                ) {
                    #if REFIT_DEBUG > 0
                    MsgStr = StrDuplicate (
                        L"Load Instance: Linux (SDBoot)"
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );
                    LOG_MSG(
                        "%s  - %s:- '%s'",
                        OffsetNext, MsgStr, EntryPath
                    );

                    MY_FREE_POOL(MsgStr);
                    #endif

                    SkipTrustChain = TRUE;
                    if (GlobalConfig.SyncTrust & ENFORCE_TRUST_LINUX) {
                        KeepTrustChain = TRUE;
                    }

                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_SYSTEMD
                        );
                    }
                }
                else if (
                    OurLoaderEntry->OSType == 'L'                          ||
                    (SubScreenBoot && IsStriStr (SelectionName, L"Linux")) ||
                    IsStriStr (EntryTitle,                      L"Linux")
                ) {
                    #if REFIT_DEBUG > 0
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );

                    if (0);
                    else if (IsStriStr (EntryPath, L"vmlinuz")) TypeStr = L" (VMLinuz)";
                    else if (IsStriStr (EntryPath, L"bzImage")) TypeStr = L" (BZImage)";
                    else if (IsStriStr (EntryPath, L"kernel"))  TypeStr = L" (Kernel)" ;
                    else if (IsStriStr (EntryPath, L"zImage"))  TypeStr = L" (ZImage)" ;
                    else                                        TypeStr = L""          ;

                    MsgStr = PoolPrint (
                        L"Load Instance: Linux%s",
                        TypeStr
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    LOG_MSG("%s  - %s", OffsetNext, MsgStr);
                    if (EntryVol->VolName == NULL) {
                        LOG_MSG(":- '%s'", EntryPath);
                    }
                    else {
                        if (IsStriStr (EntryVol->VolName, L"Partition")) {
                            LOG_MSG(" from %s", EntryVol->VolName);
                        }
                        else {
                            LOG_MSG(" from '%s' Partition", EntryVol->VolName);
                        }
                    }
                    MY_FREE_POOL(MsgStr);
                    #endif

                    SkipTrustChain = TRUE;
                    if (GlobalConfig.SyncTrust & ENFORCE_TRUST_LINUX) {
                        KeepTrustChain = TRUE;
                    }

                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_LINUX
                        );
                    }
                }
                else if (OurLoaderEntry->OSType == 'R') {
                    if (!OurLoaderEntry->UseGraphicsMode && AllowGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = TRUE;
                    }

                    #if REFIT_DEBUG > 0
                    MsgStr = StrDuplicate (
                        L"Load Instance: RefindPlus"
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );
                    LOG_MSG(
                        "%s  - %s:- '%s'",
                        OffsetNext, MsgStr, EntryPath
                    );

                    MY_FREE_POOL(MsgStr);
                    #endif
                }
                else if (
                    OurLoaderEntry->OSType == 'C'                           ||
                    (SubScreenBoot && IsStriStr (SelectionName, L"Clover")) ||
                    IsStriStr (EntryTitle,                      L"Clover")  ||
                    IsStriStr (EntryPath,                     L"\\Clover")
                ) {
                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_CLOVER
                        );
                    }

                    #if REFIT_DEBUG > 0
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );
                    MsgStr = StrDuplicate (
                        L"Load Instance: Clover"
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    LOG_MSG(
                        "%s  - %s:- '%s'",
                        OffsetNext, MsgStr, EntryPath
                    );
                    MY_FREE_POOL(MsgStr);
                    #endif

                    // Sync nvRAM
                    RunNVramSync (SelectionName, FALSE);

                    SkipTrustChain = TRUE;
                    if (GlobalConfig.SyncTrust & ENFORCE_TRUST_CLOVER) {
                        KeepTrustChain = TRUE;
                    }
                }
                else if (OurLoaderEntry->OSType == 'E') {
                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_ELILO
                        );
                    }

                    #if REFIT_DEBUG > 0
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );
                    MsgStr = StrDuplicate (
                        L"Load Instance: Elilo"
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    LOG_MSG(
                        "%s  - %s:- '%s'",
                        OffsetNext, MsgStr, EntryPath
                    );
                    MY_FREE_POOL(MsgStr);
                    #endif

                    SkipTrustChain = TRUE;
                    if (GlobalConfig.SyncTrust & ENFORCE_TRUST_OTHERS) {
                        KeepTrustChain = TRUE;
                    }
                }
                else if (OurLoaderEntry->OSType == '2') {
                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_EVERYTHING
                        );
                    }

                    #if REFIT_DEBUG > 0
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("%s:",
                        (
                            GlobalConfig.DirectBoot
                        ) ? L"Run DirectBoot" : L"Received User Input"
                    );
                    MsgStr = StrDuplicate (
                        L"Load Instance: ArcasOS"
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    LOG_MSG(
                        "%s  - %s:- '%s'",
                        OffsetNext, MsgStr, EntryPath
                    );
                    MY_FREE_POOL(MsgStr);
                    #endif

                    SkipTrustChain = TRUE;
                    if (GlobalConfig.SyncTrust & ENFORCE_TRUST_OTHERS) {
                        KeepTrustChain = TRUE;
                    }
                }
                else {
                    if (!OurLoaderEntry->UseGraphicsMode) {
                        OurLoaderEntry->UseGraphicsMode = (
                            GlobalConfig.GraphicsFor & GRAPHICS_FOR_EVERYTHING
                        );
                    }

                    i = 0;
                    while (GlobalConfig.HandleVentoy && !FoundVentoy) {
                        VentoyName = FindCommaDelimited (
                            VENTOY_NAMES, i++
                        );
                        if (VentoyName == NULL) break;

                        if (MyStrBegins (VentoyName, EntryVol->VolName)) {
                            FoundVentoy = TRUE;
                        }
                        MY_FREE_POOL(VentoyName);
                    } // while

                    #if REFIT_DEBUG > 0
                    if (!FoundVentoy) {
                        MsgStr = PoolPrint (
                            L"Load EFI File:- '%s'",
                            EntryPath
                        );
                    }
                    else {
                        MsgStr = PoolPrint (
                            L"Load Instance: Ventoy from '%s'",
                            EntryPath
                        );
                    }

                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    // DA-TAG: Using separate instances of 'Received User Input'
                    LOG_MSG("Received User Input:");
                    LOG_MSG("%s  - %s", OffsetNext, MsgStr);
                    MY_FREE_POOL(MsgStr);
                    #endif

                    if (!FoundVentoy && GlobalConfig.NvramProtectEx) {
                        // Some UEFI Windows installers/updaters may not be in the standard path
                        // So, activate NvramProtect (if set and allowed) on unidentified loaders
                        NvramGuardFlag = TRUE;
                    }
                }

                if (!FoundVentoy    &&
                    !SkipTrustChain &&
                    (GlobalConfig.SyncTrust & ENFORCE_TRUST_OTHERS)
                ) {
                    KeepTrustChain = TRUE;
                }

                if (!KeepTrustChain) {
                    Trigger = SYNC_TRUST_SKIP;
                    RunOurTool = FALSE;
                }
                else {
                    // May not return from this ... End dash line added if so
                    Trigger = RunTrustSync (OurLoaderEntry);
                    RunOurTool = TRUE;
                }

                if (Trigger != SYNC_TRUST_EXIT) {
                    if (Trigger == SYNC_TRUST_SKIP) {
                        if (NvramGuardFlag) {
                            // Start Nvram Filter
                            SetNvramGuard (SystemTable, TRUE);
                        }

                        // No end dash line ... Added in 'StartLoader'
                        StartLoader (
                            OurLoaderEntry,
                            SelectionName, RunOurTool
                        );

                        #if REFIT_DEBUG > 0
                        if (!FoundVentoy) {
                            UnexpectedReturn (L"OS Loader");
                        }
                        #endif
                    }
                    else {
                        // Using as Temp String
                        TypeStr = L"Could *NOT* Load Native Boot Chain";

                        egDisplayMessage (
                            TypeStr,
                            &BGColorFail, CENTER, 4, L"PauseSeconds"
                        );

                        #if REFIT_DEBUG > 0
                        ALT_LOG(1, LOG_STAR_SEPARATOR, L"%s", TypeStr);
                        LOG_MSG("%s    * %s", OffsetNext, TypeStr);
                        LOG_MSG("%s", OffsetNext);
                        #endif
                    }
                }

            break;
            case TAG_LEGACY:      // Legacy OS on Mac
            case TAG_LEGACY_UEFI: // Legacy OS on UEFI-PC
                OurLegacyEntry = (LEGACY_ENTRY *) ChosenOption;
                EntryVol       = OurLegacyEntry->Volume;

                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");

                if (IsStriStr (EntryVol->OSName, L"Windows")) {
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", SelectionName);
                    LOG_MSG("%s  - %s", OffsetNext, SelectionName);
                }
                else {
                    MsgStr = PoolPrint (
                        L"Load '%s-Style' Legacy Bootcode",
                        (
                            ChosenOption->Tag == TAG_LEGACY
                        ) ?  L"Mac" : L"UEFI"
                    );
                    ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                    LOG_MSG(
                        "%s  - %s for %s",
                        OffsetNext, MsgStr,
                        (
                            EntryVol
                        ) ? EntryVol->OSName : L"OS Name: 'NULL'"
                    );
                    MY_FREE_POOL(MsgStr);
                }
                #endif

                if (ChosenOption->Tag == TAG_LEGACY) {
                    // No end dash line ... Added in 'StartLegacyImageList'
                    LegacyBootMac (OurLegacyEntry, SelectionName);
                }
                else {
                    // No end dash line ... Added in 'BdsLibDoLegacyBoot'
                    LegacyBootUEFI (OurLegacyEntry, SelectionName);
                }

                #if REFIT_DEBUG > 0
                UnexpectedReturn (L"OS Loader");
                #endif

            break;
            case TAG_TOOL:     // Start a UEFI tool
                TypeStr = L"uEFI Tool";

                OurLoaderEntry = (LOADER_ENTRY *) ChosenOption;
                #if REFIT_DEBUG > 0
                MsgStr = PoolPrint (L"Start %s", TypeStr);
                ALT_LOG(1, LOG_THREE_STAR_SEP, L"%s", MsgStr);
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - %s:- '%s'", OffsetNext, MsgStr, EntryPath);
                MY_FREE_POOL(MsgStr);
                #endif

                // No end dash line ... Expected to return
                StartTool (OurLoaderEntry);

            break;
            case TAG_FIRMWARE_LOADER: // Reboot to a loader defined in nvRAM
                OurLoaderEntry = (LOADER_ENTRY *) ChosenOption;

                #if REFIT_DEBUG > 0
                LOG_MSG("%s:",
                    (
                        GlobalConfig.DirectBoot
                    ) ? L"Run DirectBoot" : L"Received User Input"
                );
                LOG_MSG("%s  - Reboot into Firmware Loader", OffsetNext);
                #endif

                // No end dash line ... Added in 'RebootIntoLoader'
                RebootIntoLoader (OurLoaderEntry);

                #if REFIT_DEBUG > 0
                UnexpectedReturn (L"Firmware Reboot");
                #endif

            break;
            case TAG_ABOUT:    // About RefindPlus
                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Show '%s' Menu", OffsetNext, LABEL_ABOUT);
                LOG_MSG("\n\n");
                #endif

                // No end dash line ... Expected to return
                AboutRefindPlus();

                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Exit '%s' Menu", OffsetNext, LABEL_ABOUT);
                LOG_MSG("\n\n");
                #endif

            break;
            case TAG_HIDDEN:  // Manage hidden tag entries
                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Show '%s' Menu", OffsetNext, LABEL_HIDDEN);
                LOG_MSG("\n\n");
                #endif

                // No end dash line ... Expected to return
                ManageHiddenTags();

                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Exit '%s' Menu", OffsetNext, LABEL_HIDDEN);
                LOG_MSG("\n\n");
                #endif

            break;
            case TAG_EXIT:    // Exit RefindPlus
                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Close RefindPlus", OffsetNext);
                OUT_TAG();
                #endif

                if ((MokProtocol) && !SecureBootUninstall()) {
                    // Just in case we get this far
                    MainLoopRunning = FALSE;
                }
                else {
                   BeginTextScreen (L" ");
                   return EFI_SUCCESS;
                }

            break;
            case TAG_FIRMWARE: // Reboot into firmware's user interface
                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Reboot into Firmware", OffsetNext);
                #endif

                // No end dash line ... Added in 'RebootIntoFirmware'
                RebootIntoFirmware();

            break;
            case TAG_CSR_ROTATE:
                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Show '%s' Menu", OffsetNext, LABEL_CSR_ROTATE);
                #endif

                // No end dash line ... Expected to return
                InitRotateCSR();

            break;
            case TAG_INSTALL:
                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Install RefindPlus", OffsetNext);
                LOG_MSG("\n\n");
                #endif

                // No end dash line ... Expected to return
                InstallRefindPlus();

            break;
            case TAG_BOOTORDER:
                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Show '%s' Menu", OffsetNext, LABEL_BOOTORDER);
                LOG_MSG("\n\n");
                #endif

                // No end dash line ... Expected to return
                ManageBootorder();

                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Exit '%s' Menu", OffsetNext, LABEL_BOOTORDER);
                LOG_MSG("\n\n");
                #endif

            break;
            case TAG_CLEAN_NVRAM:    // Clean nvRAM
                TypeStr = L"Clean/Reset nvRAM";

                #if REFIT_DEBUG > 0
                LOG_MSG("Received User Input:");
                LOG_MSG("%s  - Show '%s' Menu", OffsetNext, LABEL_CLEAN_NVRAM);
                LOG_MSG("\n\n");
                #endif

                RunOurTool = ShowInfoCleanNvram (TypeStr);
                if (!RunOurTool) {
                    #if REFIT_DEBUG > 0
                    TypeStr = L"Could *NOT* Find CleanNVram";
                    egDisplayMessage (
                        TypeStr, &BGColorFail,
                        CENTER, 2, L"PauseSeconds"
                    );
                    #endif

                    break;
                }

                k = 0;
                while (!FoundTool) {
                    FilePath = FindCommaDelimited (
                        GlobalConfig.ToolLocations, k++
                    );
                    if (FilePath == NULL) break;

                    j = 0;
                    while (!FoundTool) { // Deliberate
                        FileName = FindCommaDelimited (
                            NVRAMCLEAN_FILES, j++
                        );
                        if (FileName == NULL) break;

                        for (i = 0; i < VolumesCount; i++) {
                            // Temp string holder
                            MsgStr = PoolPrint (L"%s\\%s", FilePath, FileName);
                            if (Volumes[i]->RootDir != NULL &&
                                FileExists (Volumes[i]->RootDir, MsgStr)
                            ) {
                                OurLoaderEntry = AllocateZeroPool (
                                    sizeof (LOADER_ENTRY)
                                );
                                if (OurLoaderEntry != NULL) {
                                    OurLoaderEntry->me.Title = StrDuplicate (
                                        TypeStr
                                    );
                                    OurLoaderEntry->me.Tag     = TAG_RESET_NVRAM;
                                    OurLoaderEntry->Volume     =      Volumes[i];
                                    OurLoaderEntry->LoaderPath =          MsgStr;
                                    FoundTool                  =            TRUE;
                                }

                                break; // 'for' loop
                            }

                            MY_FREE_POOL(MsgStr);
                        } // for

                        MY_FREE_POOL(FileName);
                    } // while

                    MY_FREE_POOL(FilePath);
                } // while

                if (!FoundTool) {
                    #if REFIT_DEBUG > 0
                    MsgStr = PoolPrint (
                        L"Could *NOT* Find Tool:- '%s'",
                        TypeStr
                    );
                    ALT_LOG(1, LOG_THREE_STAR_END, L"%s", MsgStr);
                    LOG_MSG("** WARN : %s ... Return to Main Menu", MsgStr);
                    LOG_MSG("\n\n");
                    MY_FREE_POOL(MsgStr);
                    #endif

                    // Early Exit
                    break;
                }

                // DA-TAG: Delete OpenCore nvRAM Variables
                //         Ordinarily protected from deletion
                SetHardwareNvramVariable (
                    L"scan-policy",
                    &OpenCoreVendorGuid,
                    AccessFlagsBoot, 0, NULL
                );
                SetHardwareNvramVariable (
                    L"boot-redirect",
                    &OpenCoreVendorGuid,
                    AccessFlagsBoot, 0, NULL
                );
                SetHardwareNvramVariable (
                    L"boot-protect",
                    &OpenCoreVendorGuid,
                    AccessFlagsFull, 0, NULL
                );
                if (AppleFirmware) {
                    // Only Clear "CurrentPolicy" on Apple Firmware
                    SetHardwareNvramVariable (
                        L"CurrentPolicy",
                        &MicrosoftVendorGuid,
                        AccessFlagsBoot, 0, NULL
                    );
                    SetHardwareNvramVariable (
                        L"CurrentActivePolicy",
                        &MicrosoftVendorGuid,
                        AccessFlagsFull, 0, NULL
                    );
                }

                // No end dash line ... Handled in 'Reboot' below
                HandleToolRun (TypeStr, RunOurTool, OurLoaderEntry);

                #if REFIT_DEBUG > 0
                MY_MUTELOGGER_SET;
                #endif

                Status = (
                    gVarsDir != NULL
                ) ? EFI_SUCCESS : FindVarsDir();

                i = 0;
                while (1) {
                    VarNVram = FindCommaDelimited (
                        RP_NVRAM_VARIABLES, i++
                    );
                    if (VarNVram == NULL) break;

                    // Clear Emulated Variable Storage
                    if (!EFI_ERROR(Status)) {
                        egSaveFile (gVarsDir, VarNVram, NULL, 0);
                    }

                    // Clear Hardware Variable Storage
                    SetHardwareNvramVariable (
                        VarNVram,
                        &RefindPlusGuid,
                        AccessFlagsFull, 0, NULL
                    );
                    SetHardwareNvramVariable (
                        VarNVram,
                        &RefindPlusOldGuid,
                        AccessFlagsFull, 0, NULL
                    );

                    MY_FREE_POOL(VarNVram);
                } // while {Infinite}

                // Force nvRAM garbage collection on Macs
                if (AppleFirmware) {
                    ResetNVRam = 1;
                    REFIT_CALL_5_WRAPPER(
                        gRT->SetVariable, L"ResetNVRam",
                        &AppleBootGuid, AccessFlagsFull,
                        sizeof (ResetNVRam), &ResetNVRam
                    );
                }

                #if REFIT_DEBUG > 0
                MY_MUTELOGGER_OFF;

                LOG_MSG("INFO: Cleaned nvRAM");
                LOG_MSG("\n\n");
                #endif

            // No break ... Drop into TAG_REBOOT
            case TAG_REBOOT:    // Reboot
                ResetCall (L"System Restart", TRUE);

                // Just in case we get this far
                MainLoopRunning = FALSE;

            break;
            case TAG_SHUTDOWN: // Shut Down
                ResetCall (L"System Shutdown", FALSE);

                // Just in case we get this far
                MainLoopRunning = FALSE;

            break;
        } // switch

        // Disable DirectBoot if still active after first loop
        if (GlobalConfig.DirectBoot) {
            GlobalConfig.DirectBoot = FALSE;
            MainMenu->TimeoutSeconds = GlobalConfig.Timeout = 0;
            DrawScreenHeader (MainMenu->Title);
        }

        // Flag at least one loop done
        OneMainLoop = TRUE;
    } // while

    // Things have gone wrong if we end up here ... Try to reboot.
    // Go into a dead loop if the reboot attempt fails.
    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_THIN_SEP,
        L"Unexpected Main Loop Exit ... Try to Reboot!!"
    );

    LOG_MSG("Fallback: System Restart...");
    LOG_MSG("\n");
    LOG_MSG("Screen Termination:");
    LOG_MSG("\n");
    #endif

    TerminateScreen();

    #if REFIT_DEBUG > 0
    LOG_MSG("System Reset:");
    LOG_MSG("\n\n");
    #endif

    REFIT_CALL_4_WRAPPER(
        gRT->ResetSystem, EfiResetCold,
        EFI_SUCCESS, 0, NULL
    );

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_THIN_SEP,
        L"Reset After Unexpected Main Loop Exit:- 'FAILED!!'"
    );
    #endif

    SwitchToText (FALSE);

    MsgStr = StrDuplicate (
        L"E N T E R I N G   D E A D   L O O P"
    );

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
    ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
    LOG_MSG("INFO: %s", MsgStr);
    OUT_TAG();
    #endif

    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_SET;
    #endif
    REFIT_CALL_2_WRAPPER(
        gST->ConOut->SetAttribute,
        gST->ConOut, ATTR_ERROR
    );
    PrintUglyText (MsgStr, NEXTLINE);
    REFIT_CALL_2_WRAPPER(
        gST->ConOut->SetAttribute,
        gST->ConOut, ATTR_BASIC
    );
    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;
    #endif

    MY_FREE_POOL(MsgStr);

    PauseForKey();
    RefitDeadLoop();

    return EFI_SUCCESS;
} // EFI_STATUS EFIAPI efi_main()
