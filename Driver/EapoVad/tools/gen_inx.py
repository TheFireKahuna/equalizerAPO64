#!/usr/bin/env python3
"""Generates Driver/EapoVad.inx for a pool of N virtual render endpoints.

N must equal EAPO_VAD_POOL_SIZE in Driver/minipairs.h. The KSNAME strings (WaveEapo<i>,
TopologyEapo<i>) must match the names in the EAPO_SPEAKER_ENDPOINT(...) lines there.

    python tools/gen_inx.py [N]        (default 8)
"""
import sys, pathlib

N = int(sys.argv[1]) if len(sys.argv) > 1 else 8

head = r'''[Version]
Signature   = "$Windows NT$"
Class       = MEDIA
Provider    = %ProviderName%
ClassGUID   = {4d36e96c-e325-11ce-bfc1-08002be10318}
DriverVer   = 12/05/2026, 1.0.0.1
CatalogFile = eapovad.cat
PnpLockDown = 1

[SourceDisksNames]
222="EqualizerAPO Virtual Audio Driver Disk","",222

[SourceDisksFiles]
eapovad.sys=222

[SignatureAttributes]
eapovad.sys=SignatureAttributes.DRM

[SignatureAttributes.DRM]
DRMLevel=1300

[Manufacturer]
%MfgName%=EAPO,NT$ARCH$.10.0

[EAPO.NT$ARCH$.10.0]
%EAPO.DeviceDesc%=EAPO_VAD, Root\EapoVad

[DestinationDirs]
EAPO_VAD.CopyList=13 ; 13=Package's DriverStore directory

[EAPO_VAD.CopyList]
eapovad.sys

[EAPO_VAD.AddReg]
HKR,,AssociatedFilters,,"wdmaud,swmidi,redbook"
HKR,,Driver,,eapovad.sys

HKR,Drivers,SubClasses,,"wave,midi,mixer"

HKR,Drivers\wave\wdmaud.drv,Driver,,wdmaud.drv
HKR,Drivers\midi\wdmaud.drv,Driver,,wdmaud.drv
HKR,Drivers\mixer\wdmaud.drv,Driver,,wdmaud.drv

HKR,Drivers\wave\wdmaud.drv,Description,,%EAPO.DeviceDesc%
HKR,Drivers\midi\wdmaud.drv,Description,,%EAPO.DeviceDesc%
HKR,Drivers\mixer\wdmaud.drv,Description,,%EAPO.DeviceDesc%

;======================================================
; render interfaces (generated, one set per pool endpoint)
;======================================================
'''

iface = ''
for i in range(N):
    iface += f'''
[EAPO.I.WaveEapo{i}]
AddReg=EAPO.I.WaveEapo{i}.AddReg

[EAPO.I.WaveEapo{i}.AddReg]
HKR,,CLSID,,%Proxy.CLSID%
HKR,,FriendlyName,,%EAPO.WaveEapo{i}.szPname%

[EAPO.I.TopologyEapo{i}]
AddReg=EAPO.I.TopologyEapo{i}.AddReg

[EAPO.I.TopologyEapo{i}.AddReg]
HKR,,CLSID,,%Proxy.CLSID%
HKR,,FriendlyName,,%EAPO.TopologyEapo{i}.szPname%

HKR,EP\\0,%PKEY_AudioEndpoint_Association%,,%KSNODETYPE_ANY%

; The following line opts in to pull (event driven) mode.
HKR,EP\\0,%PKEY_AudioEndpoint_Supports_EventDriven_Mode%,0x00010001,0x1
'''

mid = r'''
;======================================================
; install
;======================================================
[EAPO_VAD.NT]
Include=ks.inf,wdmaudio.inf
Needs=KS.Registration, WDMAUDIO.Registration
CopyFiles=EAPO_VAD.CopyList
AddReg=EAPO_VAD.AddReg

[EAPO_VAD.NT.Interfaces]
'''
for i in range(N):
    mid += f'''AddInterface=%KSCATEGORY_AUDIO%, %KSNAME_WaveEapo{i}%, EAPO.I.WaveEapo{i}
AddInterface=%KSCATEGORY_RENDER%, %KSNAME_WaveEapo{i}%, EAPO.I.WaveEapo{i}
AddInterface=%KSCATEGORY_REALTIME%, %KSNAME_WaveEapo{i}%, EAPO.I.WaveEapo{i}
AddInterface=%KSCATEGORY_AUDIO%, %KSNAME_TopologyEapo{i}%, EAPO.I.TopologyEapo{i}
AddInterface=%KSCATEGORY_TOPOLOGY%, %KSNAME_TopologyEapo{i}%, EAPO.I.TopologyEapo{i}

'''

tail = r'''[EAPO_VAD.NT.Services]
AddService=eapovad,0x00000002,EAPO_VAD_Service_Inst

[EAPO_VAD_Service_Inst]
DisplayName=%EAPO.SvcDesc%
ServiceType=1
StartType=3
ErrorControl=1
ServiceBinary=%13%\eapovad.sys

[EAPO_VAD.NT.HW]
AddReg = AUDIOHW.AddReg

[AUDIOHW.AddReg]
; FILE_DEVICE_SOUND
HKR,,DeviceType,0x10001,0x0000001D
; SDDL_DEVOBJ_SYS_ALL_ADM_RWX_WORLD_RWX_RES_RWX
HKR,,Security,,"D:P(A;;GA;;;SY)(A;;GRGWGX;;;BA)(A;;GRGWGX;;;WD)(A;;GRGWGX;;;RC)"

;======================================================
; WDF
;======================================================
[EAPO_VAD.NT.Wdf]
KmdfService = eapovad, EAPO_VAD_WdfSect
[EAPO_VAD_WdfSect]
KmdfLibraryVersion = $KMDFVERSION$

;======================================================
; COMMON
;======================================================
[Strings]

;Non-localizable
'''
strings = ''
for i in range(N):
    strings += f'KSNAME_WaveEapo{i}="WaveEapo{i}"\nKSNAME_TopologyEapo{i}="TopologyEapo{i}"\n'
strings += r'''
Proxy.CLSID="{17CCA71B-ECD7-11D0-B908-00A0C9223196}"
KSCATEGORY_AUDIO="{6994AD04-93EF-11D0-A3CC-00A0C9223196}"
KSCATEGORY_RENDER="{65E8773E-8F56-11D0-A3B9-00A0C9223196}"
KSCATEGORY_REALTIME ="{EB115FFC-10C8-4964-831D-6DCB02E6F23F}"
KSCATEGORY_TOPOLOGY = "{DDA54A40-1E4C-11D1-A050-405705C10000}"

KSNODETYPE_ANY   = "{00000000-0000-0000-0000-000000000000}"

PKEY_AudioEndpoint_Association               = "{1DA5D803-D492-4EDD-8C23-E0C0FFEE7F0E},2"
PKEY_AudioEndpoint_Supports_EventDriven_Mode = "{1DA5D803-D492-4EDD-8C23-E0C0FFEE7F0E},7"

;Localizable

ProviderName = "EqualizerAPO"
MfgName      = "EqualizerAPO"

EAPO.DeviceDesc="Equalizer APO Virtual Audio Device"
EAPO.SvcDesc="Equalizer APO Virtual Audio Device Driver"

;; friendly names of the pool endpoints (the app renames used endpoints to "<device> (Changed)")
'''
for i in range(N):
    strings += f'EAPO.WaveEapo{i}.szPname="Equalizer APO Wave {i+1}"\nEAPO.TopologyEapo{i}.szPname="Equalizer APO Output {i+1}"\n'

text = head + iface + mid + tail + strings
out = pathlib.Path(__file__).resolve().parent.parent / 'Driver' / 'EapoVad.inx'
out.write_bytes(b'\xff\xfe' + text.replace('\n', '\r\n').encode('utf-16-le'))
print(f'wrote {out} ({N} endpoints)')
