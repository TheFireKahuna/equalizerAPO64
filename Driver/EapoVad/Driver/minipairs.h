/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    minipairs.h

Abstract:

    Local audio endpoint filter definitions.

    EqualizerAPO virtual device driver (fork of the SysVAD sample, MS-PL):
    only a POOL of render endpoints is registered. They are sinks; the user-mode
    engine records them with WASAPI loopback. There are no capture endpoints. 

--*/

#ifndef _SYSVAD_MINIPAIRS_H_
#define _SYSVAD_MINIPAIRS_H_

#include "speakertopo.h"
#include "speakertoptable.h"
#include "speakerwavtable.h"

NTSTATUS
CreateMiniportWaveRTSYSVAD
( 
    _Out_       PUNKNOWN *,
    _In_        REFCLSID,
    _In_opt_    PUNKNOWN,
    _In_        POOL_FLAGS,
    _In_        PUNKNOWN,
    _In_opt_    PVOID,
    _In_        PENDPOINT_MINIPAIR
);

NTSTATUS
CreateMiniportTopologySYSVAD
( 
    _Out_       PUNKNOWN *,
    _In_        REFCLSID,
    _In_opt_    PUNKNOWN,
    _In_        POOL_FLAGS,
    _In_        PUNKNOWN,
    _In_opt_    PVOID,
    _In_        PENDPOINT_MINIPAIR
);

//
// Describe buffer size constraints for WaveRT buffers
//
static struct
{
    KSAUDIO_PACKETSIZE_CONSTRAINTS2 TransportPacketConstraints;
    KSAUDIO_PACKETSIZE_PROCESSINGMODE_CONSTRAINT AdditionalProcessingConstraints[1];
} SysvadWaveRtPacketSizeConstraintsRender =
{
    {
        2 * HNSTIME_PER_MILLISECOND,                // 2 ms minimum processing interval
        FILE_BYTE_ALIGNMENT,                        // 1 byte packet size alignment
        0,                                          // no maximum packet size constraint
        2,                                          // 2 processing constraints follow
        {
            STATIC_AUDIO_SIGNALPROCESSINGMODE_DEFAULT,          // constraint for default processing mode
            128,                                                // 128 samples per processing frame
            0,                                                  // NA hns per processing frame
        },
    },
    {
        {
            STATIC_AUDIO_SIGNALPROCESSINGMODE_MOVIE,            // constraint for movie processing mode
            1024,                                               // 1024 samples per processing frame
            0,                                                  // NA hns per processing frame
        },
    }
};

const SYSVAD_DEVPROPERTY SysvadWaveFilterInterfacePropertiesRender[] =
{
    {
        &DEVPKEY_KsAudio_PacketSize_Constraints2,           // Key
        DEVPROP_TYPE_BINARY,                                // Type
        sizeof(SysvadWaveRtPacketSizeConstraintsRender),    // BufferSize
        &SysvadWaveRtPacketSizeConstraintsRender,           // Buffer
    },
};

static struct
{
    KSAUDIO_PACKETSIZE_CONSTRAINTS2 TransportPacketConstraints;
} SysvadWaveRtPacketSizeConstraintsCapture =
{
    {
        2 * HNSTIME_PER_MILLISECOND,                            // 2 ms minimum processing interval
        FILE_BYTE_ALIGNMENT,                                    // 1 byte packet size alignment
        0x100000,                                               // 1 MB maximum packet size
        1,                                                      // 1 processing constraint follows
        {
            STATIC_AUDIO_SIGNALPROCESSINGMODE_COMMUNICATIONS,   // constraint for communications processing mode
            0,                                                  // NA samples per processing frame
            20 * HNSTIME_PER_MILLISECOND,                       // 200000 hns (20ms) per processing frame
        },
    },
};

const SYSVAD_DEVPROPERTY SysvadWaveFilterInterfacePropertiesCapture[] =
{
    {
        &DEVPKEY_KsAudio_PacketSize_Constraints2,           // Key
        DEVPROP_TYPE_BINARY,                                // Type
        sizeof(SysvadWaveRtPacketSizeConstraintsCapture),   // BufferSize
        &SysvadWaveRtPacketSizeConstraintsCapture,          // Buffer
    },
};

//
// Render miniports.
//

/*********************************************************************
* Topology/Wave bridge connection for speaker (internal)             *
*                                                                    *
*              +------+                +------+                      *
*              | Wave |                | Topo |                      *
*              |      |                |      |                      *
* System   --->|0    2|---> Loopback   |      |                      *
*              |      |                |      |                      *
* Offload  --->|1    3|--------------->|0    1|---> Line Out         *
*              |      |                |      |                      *
*              +------+                +------+                      *
*********************************************************************/
static
PHYSICALCONNECTIONTABLE SpeakerTopologyPhysicalConnections[] =
{
    {
        KSPIN_TOPO_WAVEOUT_SOURCE,  // TopologyIn
        KSPIN_WAVE_RENDER_SOURCE,   // WaveOut
        CONNECTIONTYPE_WAVE_OUTPUT
    }
};

//
// Pool of virtual render endpoints. Endpoints can not be created at runtime with PortCls,
// so a fixed number is registered. The names must match KSNAME_* in the INF; the INF is
// generated by Driver/tools/gen_inf.py with the same EAPO_VAD_POOL_SIZE.
//
#define EAPO_VAD_POOL_SIZE 8

#define EAPO_SPEAKER_ENDPOINT(topoName, waveName)                                \
{                                                                                \
    eSpeakerDevice,                                                              \
    topoName, NULL,                                                              \
    CreateMiniportTopologySYSVAD,                                                \
    &SpeakerTopoMiniportFilterDescriptor,                                        \
    0, NULL,                                                                     \
    waveName, NULL,                                                              \
    CreateMiniportWaveRTSYSVAD,                                                  \
    &SpeakerWaveMiniportFilterDescriptor,                                        \
    ARRAYSIZE(SysvadWaveFilterInterfacePropertiesRender),                        \
    SysvadWaveFilterInterfacePropertiesRender,                                   \
    SPEAKER_DEVICE_MAX_CHANNELS,                                                 \
    SpeakerPinDeviceFormatsAndModes,                                             \
    SIZEOF_ARRAY(SpeakerPinDeviceFormatsAndModes),                               \
    SpeakerTopologyPhysicalConnections,                                          \
    SIZEOF_ARRAY(SpeakerTopologyPhysicalConnections),                            \
    ENDPOINT_OFFLOAD_SUPPORTED,                                                  \
    SpeakerModulesWaveFilter,                                                    \
    SIZEOF_ARRAY(SpeakerModulesWaveFilter),                                      \
    &SpeakerModuleNotificationDeviceId,                                          \
}

static
ENDPOINT_MINIPAIR EapoVadPool[EAPO_VAD_POOL_SIZE] =
{
    EAPO_SPEAKER_ENDPOINT(L"TopologyEapo0", L"WaveEapo0"),
    EAPO_SPEAKER_ENDPOINT(L"TopologyEapo1", L"WaveEapo1"),
    EAPO_SPEAKER_ENDPOINT(L"TopologyEapo2", L"WaveEapo2"),
    EAPO_SPEAKER_ENDPOINT(L"TopologyEapo3", L"WaveEapo3"),
    EAPO_SPEAKER_ENDPOINT(L"TopologyEapo4", L"WaveEapo4"),
    EAPO_SPEAKER_ENDPOINT(L"TopologyEapo5", L"WaveEapo5"),
    EAPO_SPEAKER_ENDPOINT(L"TopologyEapo6", L"WaveEapo6"),
    EAPO_SPEAKER_ENDPOINT(L"TopologyEapo7", L"WaveEapo7"),
};

//=============================================================================
//
// Render miniport pairs.
//
static
PENDPOINT_MINIPAIR  g_RenderEndpoints[EAPO_VAD_POOL_SIZE] =
{
    &EapoVadPool[0],
    &EapoVadPool[1],
    &EapoVadPool[2],
    &EapoVadPool[3],
    &EapoVadPool[4],
    &EapoVadPool[5],
    &EapoVadPool[6],
    &EapoVadPool[7],
};

#define g_cRenderEndpoints  (SIZEOF_ARRAY(g_RenderEndpoints))

//=============================================================================
//
// Capture miniport pairs: none. (InstallAllCaptureFilters loops over g_cCaptureEndpoints == 0 entries.)
//
static
PENDPOINT_MINIPAIR  g_CaptureEndpoints[1] = { NULL };

#define g_cCaptureEndpoints 0

//=============================================================================
//
// Total miniports = # endpoints * 2 (topology + wave).
//
#define g_MaxMiniports  ((g_cRenderEndpoints + g_cCaptureEndpoints) * 2)

#endif // _SYSVAD_MINIPAIRS_H_
