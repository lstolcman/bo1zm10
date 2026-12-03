#include "snd_driver_xaudio2.h"
#include <ui/ui_main.h>
#include "snd_stream.h"
#include "snd_db.h"
#include <qcommon/common.h>
#include "snd_public_async.h"
#include <gfx_d3d/r_cinematic.h>
#include "snd_dvar.h"
#include "snd_utils.h"
#include "snd_radverb.h"
#include "snd_bank.h"
#include "snd_globals.h"
#include <win32/win_main.h>
#include <qcommon/str_fold.h>

const dvar_t *sd_xa2_num_devices;
const dvar_t *sd_xa2_can_switch_device;
const dvar_t *sd_xa2_device_guid;
const dvar_t *sd_xa2_device_name;
// Task 15: the SP Options -> Audio dropdown's dvar. The retail menus read/write this (options_sound/123,
// onOpen setfromdvar from sd_xa2_device_name) and the Apply popup copies it back into the engine dvar.
// This port never registered it, so the dropdown's selection went nowhere.
const dvar_t *ui_sd_xa2_device_name;

SoundState g_sd;
char sd_xa2_device_names[16][256];
const char *sd_xa2_devices_value_list[16];
const char *sd_xa2_device_guids_value_list[16];
int sd_xa2_device_indices[16];
_GUID sd_deviceGUIDs[16];
char sd_xa2_device_guids[16][256];
// Task 22 follow-up: the list index of the endpoint Windows has as the default multimedia
// device. Kept only for the "saved device overrides the Windows default" log line.
static int s_sdXAudio2WindowsDefaultListIndex = -1;
// Issue 1: bo1_snd_devscan_trace makes every quiet scan print its cadence line. The failure
// flags keep a repeated scan failure from flooding the log.
static const dvar_t *s_sdDevscanTrace;
static bool s_sdQuietScanFailedLogged;
static bool s_sdQuietDetailFailLogged;
static bool s_sdLastCapped;

unsigned int g_xaudio27 = 1;
const int sd_max_num_devices = 16;

bool __cdecl SD_Xaudio2CanInit()
{
    return g_xaudio27 != 0;
}

bool SND_IsVoiceFree(int voiceIndex)
{
    return !g_snd.voiceAliasHash[voiceIndex];
}

SDXA2SourceEffect *__cdecl SDXA2_VoiceDspAllocate()
{
    SDXA2SourceEffect *dsp; // [esp+4h] [ebp-8h]
    unsigned int i; // [esp+8h] [ebp-4h]

    for ( i = 0; i < 148; ++i )
    {
        dsp = &g_sd.voiceDsp[i];
        if ( dsp->AddRef() == 2 )
        {
            DWORD count = dsp->Release();
            iassert(count == 1);
            return dsp;
        }
        dsp->Release();
    }

    iassert(0);
    return 0;
}

void __cdecl SD_TruncateAudioDeviceNames(Font_s *font, float scale, int size)
{
    int j; // [esp+18h] [ebp-Ch]
    char *name; // [esp+1Ch] [ebp-8h]
    int i; // [esp+20h] [ebp-4h]

    for ( i = 0; i < 16; ++i )
    {
        name = sd_xa2_device_names[i];
        for ( j = strlen(name) - 1; j >= 0 && UI_TextWidth(name, 0, font, scale) > size; --j )
            name[j] = 0;
    }
}

void __cdecl SD_XAudio2Done()
{
    if ( g_sd.xa2 )
    {
        g_sd.xa2->Release();
        g_sd.xa2 = 0;
        g_sd.deviceGUIDValid = 0;
        g_sd.deviceIndex = -1;
        memset(&g_sd.deviceGUID, 0, sizeof(g_sd.deviceGUID));
        CoUninitialize();
    }
}

unsigned int __cdecl SDXA2_ChannelFixup(unsigned int outputChannels, unsigned int channel)
{
    if ( outputChannels != 8 )
        return channel;
    switch ( channel )
    {
        case 4u:
            return 6;
        case 5u:
            return 7;
        case 6u:
            return 4;
        case 7u:
            return 5;
        default:
            return channel;
    }
}

IXAudio2SubmixVoice *__cdecl SD_CreateBus(
                unsigned int inputChannelCount,
                unsigned int outputChannelCount,
                unsigned int sampleRate,
                unsigned int stage,
                SDXA2Effect *dsp,
                IXAudio2Voice *outputVoice)
{
    float v7; // [esp+0h] [ebp-140h]
    unsigned int j; // [esp+8h] [ebp-138h]
    unsigned int i; // [esp+Ch] [ebp-134h]
    HRESULT hr; // [esp+10h] [ebp-130h]
    IXAudio2SubmixVoice *voice; // [esp+14h] [ebp-12Ch] BYREF
    float matrix[65]; // [esp+18h] [ebp-128h] BYREF
    XAUDIO2_VOICE_SENDS sends; // [esp+11Ch] [ebp-24h] BYREF
    XAUDIO2_EFFECT_CHAIN effects; // [esp+124h] [ebp-1Ch] BYREF
    XAUDIO2_EFFECT_DESCRIPTOR effectDescriptors[1]; // [esp+12Ch] [ebp-14h] BYREF
    XAUDIO2_SEND_DESCRIPTOR outputSend; // [esp+138h] [ebp-8h] BYREF

    outputSend.Flags = 0;
    outputSend.pOutputVoice = outputVoice;
    sends.SendCount = 1;
    sends.pSends = &outputSend;
    effectDescriptors[0].pEffect = (CXAPOBase*)dsp;
    effectDescriptors[0].InitialState = 1;
    effectDescriptors[0].OutputChannels = inputChannelCount;
    effects.EffectCount = 1;
    effects.pEffectDescriptors = effectDescriptors;

    hr = g_sd.xa2->CreateSubmixVoice(
                 &voice,
                 inputChannelCount,
                 sampleRate,
                 0,
                 stage,
                 &sends,
                 dsp != 0 ? &effects : 0);

    iassert(hr == S_OK);
    iassert(inputChannelCount <= 8);
    iassert(outputChannelCount <= 8);

    for ( i = 0; i < inputChannelCount; ++i )
    {
        for ( j = 0; j < outputChannelCount; ++j )
        {
            if ( i == j )
                v7 = 1.0f;
            else
                v7 = 0.0f;
            matrix[i + j * inputChannelCount] = v7;
        }
    }

    hr = voice->SetOutputMatrix(outputVoice, inputChannelCount, outputChannelCount, matrix, 0);
    iassert(hr == S_OK);

    return voice;
}

void __cdecl SD_StopVoice(int voiceIndex)
{
    unsigned int i; // [esp+0h] [ebp-8h]
    int streamVoice; // [esp+4h] [ebp-4h]

    if ( g_sd.voices[voiceIndex] )
    {
        g_sd.voices[voiceIndex]->Stop(0, 0);
        g_sd.voices[voiceIndex]->DestroyVoice();
        g_sd.voices[voiceIndex] = 0;
    }
    if ( SND_IsStream(voiceIndex) )
    {
        streamVoice = iSND_GetStreamChannel(voiceIndex);
        for ( i = 0; i < 2; ++i )
            iSND_ReleaseStreamBuffer(streamVoice, i);
        if ( Snd_StreamStatus(streamVoice) )
            Snd_StreamClose(streamVoice);
    }
}

unsigned int __cdecl iSND_GetStreamChannel(unsigned int index)
{
    iassert(index >= (0) && index < (0) + 10);
    return index;
}

void __cdecl iSND_ReleaseStreamBuffer(unsigned int streamVoice, unsigned int bufferIndex)
{
    char *releaseWindow; // [esp+4h] [ebp-8h]

    iassert(streamVoice < SND_MAX_STREAM_VOICES);
    iassert(bufferIndex < StreamVoice::BUFFER_COUNT);

    releaseWindow = (char *)InterlockedExchange((volatile unsigned int *)&g_sd.streamVoices[streamVoice].buffers[bufferIndex].pAudioData, 0);

    if (releaseWindow)
    {
        Snd_StreamReleaseWindow(streamVoice, releaseWindow);
    }
}

int __cdecl SND_StartAliasStream(SndStartAliasInfo *startAliasInfo, unsigned int voiceIndex)
{
    unsigned int primeSize; // [esp+8h] [ebp-118h]
    char *primeData; // [esp+Ch] [ebp-114h]
    char filename2[260]; // [esp+10h] [ebp-110h] BYREF
    int streamVoice; // [esp+118h] [ebp-8h]
    const snd_alias_t *alias; // [esp+11Ch] [ebp-4h]

    alias = startAliasInfo->alias;
    streamVoice = iSND_GetStreamChannel(voiceIndex);
    SND_AliasGetFileName(alias, filename2, 256);
    if (alias->soundFile->exists)
    {
        primeSize = 0;
        primeData = 0;
        if ((alias->flags & 0xC000) >> 14 == 3 && alias->soundFile->u.streamSnd->primeSnd)
        {
            primeData = alias->soundFile->u.streamSnd->primeSnd->buffer;
            primeSize = alias->soundFile->u.streamSnd->primeSnd->size;
        }
        Snd_StreamOpen(streamVoice, filename2, (alias->flags & 1) != 0, primeSize, primeData);
        SND_SetVoiceStartInfo(voiceIndex, startAliasInfo);
        SND_SetSoundFileVoiceInfo(voiceIndex, 0, 0, 0, 0, SFLS_LOADING);
        SD_UpdateVoice(voiceIndex);
        if (g_snd.voice[voiceIndex].alias)
            return startAliasInfo->playbackId;
        else
            return -1;
    }
    else
    {
        Com_PrintError(
            1,
            "Tried to play streamed sound '%s' from alias '%s', but it was not found at load time.\n",
            filename2,
            alias->name);
        return SND_SetPlaybackIdNotPlayed(voiceIndex);
    }
}

void __cdecl SD_UpdateStreamVoice(int voiceIndex)
{
    XAUDIO2_BUFFER *buffer; // eax
    unsigned int bufferIndex; // [esp+Ch] [ebp-48h]
    StreamVoice *sv; // [esp+14h] [ebp-40h]
    char *data; // [esp+18h] [ebp-3Ch] BYREF
    XAUDIO2_VOICE_STATE voiceState; // [esp+1Ch] [ebp-38h] BYREF
    unsigned int size; // [esp+2Ch] [ebp-28h] BYREF
    unsigned int position; // [esp+30h] [ebp-24h] BYREF
    unsigned int lengthMS; // [esp+34h] [ebp-20h]
    const snd_asset *header; // [esp+38h] [ebp-1Ch]
    snd_voice_t *voice; // [esp+3Ch] [ebp-18h]
    snd_stream_status status; // [esp+40h] [ebp-14h]
    int streamVoice; // [esp+44h] [ebp-10h]
    XAUDIO2_BUFFER_WMA bufferWMA; // [esp+48h] [ebp-Ch] BYREF
    int isLooping; // [esp+50h] [ebp-4h]
    HRESULT err;

    streamVoice = iSND_GetStreamChannel(voiceIndex);
    status = Snd_StreamStatus(streamVoice);
    voice = &g_snd.voice[voiceIndex];
    isLooping = (voice->alias->flags & 1) != 0;
    header = 0;
    bufferWMA.pDecodedPacketCumulativeBytes = 0;
    bufferWMA.PacketCount = 0;

    if (!status || status == SND_STREAM_STARVING || !Snd_StreamGetHeader(streamVoice))
    {
        return;
    }

    if (status == SND_STREAM_ERROR)
    {
        iSND_ChannelError(voiceIndex);
        return;
    }

    if (g_sd.voices[voiceIndex])
    {
        goto LABEL_11;
    }

    if (status != SND_STREAM_OK)
    {
        return;
    }

    header = Snd_StreamGetHeader(streamVoice);
    if (!iSND_CreateVoice(voiceIndex, header, isLooping, (g_snd.voice[voiceIndex].alias->flags & 0x3000) >> 12))
    {
        iSND_ChannelError(voiceIndex);
        return;

    }
    lengthMS = 1000LL * header->frame_count / header->frame_rate;
    SND_SetSoundFileVoiceInfo(voiceIndex, header->channel_count, header->frame_rate, lengthMS, 0, SFLS_LOADED);
    SND_UpdateVoice(&g_snd.voice[voiceIndex], 0.0);
    if (header->format == SND_ASSET_FORMAT_WMA)
    {
        bufferWMA.PacketCount = header->seek_table_count;
        bufferWMA.pDecodedPacketCumulativeBytes = header->seek_table;
    }
LABEL_11:
    while (Snd_StreamGetFreeWindows(streamVoice))
    {
        g_sd.voices[voiceIndex]->GetState(&voiceState);
        if (voiceState.BuffersQueued >= 2)
            break;
        status = Snd_StreamAcquireWindow(streamVoice, &size, &position, &data);
        switch (status)
        {
        case SND_STREAM_OK:
            if (!header)
            {
                header = Snd_StreamGetHeader(streamVoice);
                if (header->format == SND_ASSET_FORMAT_WMA)
                {
                    bufferWMA.PacketCount = header->seek_table_count;
                    bufferWMA.pDecodedPacketCumulativeBytes = header->seek_table;
                }
            }
            sv = &g_sd.streamVoices[streamVoice];
            bufferIndex = sv->bufferQueuedCount % 2;
            ++sv->bufferQueuedCount;
            buffer = &sv->buffers[bufferIndex];
            memset(buffer, 0, sizeof(XAUDIO2_BUFFER));
            buffer->AudioBytes = size;
            iassert(!buffer->pAudioData);
            buffer->pAudioData = (const unsigned __int8 *)data;
            buffer->pContext = (void *)(bufferIndex | (streamVoice << 8));

            err = g_sd.voices[voiceIndex]->SubmitSourceBuffer(buffer, header->format != SND_ASSET_FORMAT_WMA ? 0 : &bufferWMA);
            iassert(err == S_OK); // ADD
            break;
        case SND_STREAM_STARVING:
            return;
        case SND_STREAM_EOF:
            if (!voiceState.BuffersQueued)
            {
                SND_StopVoice(voiceIndex);
            }
            return;
        case SND_STREAM_ERROR:
            iSND_ChannelError(voiceIndex);
            return;
        }
    }
}

int __cdecl iSND_CreateVoice(int voiceIndex, const snd_asset *snd, int isLooping, int bus)
{
    IXAudio2SubmixVoice *masterBus; // [esp+1Ch] [ebp-ECh]
    snd_asset_format format; // [esp+20h] [ebp-E8h]
    HRESULT hr; // [esp+38h] [ebp-D0h]
    bool isStreaming; // [esp+3Ch] [ebp-CCh]
    my_adpcmwaveformat_tag AWFT; // [esp+40h] [ebp-C8h] BYREF
    XAUDIO2_EFFECT_DESCRIPTOR effect;        // [esp+98h] [ebp-70h] BYREF
    int streamVoice; // [esp+A4h] [ebp-64h]
    WAVEFORMATEXTENSIBLE WFXE;               // [esp+A8h] [ebp-60h] BYREF
    VoiceInfo *voiceInfo; // [esp+D4h] [ebp-34h]
    XAUDIO2_SEND_DESCRIPTOR outputVoices[2]; // [esp+E0h] [ebp-28h] BYREF
    bool isStereo; // [esp+F6h] [ebp-12h]
    bool isADPCM; // [esp+F7h] [ebp-11h]
    XAUDIO2_VOICE_SENDS sendList;            // [esp+F8h] [ebp-10h] BYREF
    XAUDIO2_EFFECT_CHAIN fxChain;            // [esp+100h] [ebp-8h] BYREF

    isStreaming = SND_IsStream(voiceIndex);
    streamVoice = isStreaming ? iSND_GetStreamChannel(voiceIndex) : -1;
    isStereo = snd->channel_count != 1;
    isADPCM = snd->format == SND_ASSET_FORMAT_MSADPCM;
    voiceInfo = &g_sd.voiceInfos[voiceIndex];

    memset(&WFXE, 0, sizeof(WFXE));
    memset(&AWFT, 0, sizeof(AWFT));

    AWFT.aCoef[0].iCoef1 = 256;
    AWFT.aCoef[0].iCoef2 = 0;
    AWFT.aCoef[1].iCoef1 = 512;
    AWFT.aCoef[1].iCoef2 = -256;
    AWFT.aCoef[2].iCoef1 = 0;
    AWFT.aCoef[2].iCoef2 = 0;
    AWFT.aCoef[3].iCoef1 = 192;
    AWFT.aCoef[3].iCoef2 = 64;
    AWFT.aCoef[4].iCoef1 = 240;
    AWFT.aCoef[4].iCoef2 = 0;
    AWFT.aCoef[5].iCoef1 = 460;
    AWFT.aCoef[5].iCoef2 = -208;
    AWFT.aCoef[6].iCoef1 = 392;
    AWFT.aCoef[6].iCoef2 = -232;

    WAVEFORMATEX *wfx = isADPCM ? &AWFT.wfx : &WFXE.Format;
    wfx->nChannels = snd->channel_count;
    format = snd->format;

    if (format)
    {
        if (format == SND_ASSET_FORMAT_MSADPCM)
        {
            wfx->wFormatTag = 2;
            wfx->nChannels = snd->channel_count;
            wfx->nBlockAlign = 262 * snd->channel_count;
            AWFT.wSamplesPerBlock = 2 * wfx->nBlockAlign / wfx->nChannels - 12;
            AWFT.wNumCoef = 7;
            wfx->nSamplesPerSec = snd->frame_rate;
            wfx->wBitsPerSample = 4;
            wfx->cbSize = 32;
            wfx->nAvgBytesPerSec = (__int64)(wfx->nSamplesPerSec * (unsigned __int64)wfx->nBlockAlign) / AWFT.wSamplesPerBlock;
        }
        else
        {
            if (format != SND_ASSET_FORMAT_WMA)
            {
                Com_PrintError(9, "invalid asset for alias %s\n", g_snd.voice[voiceIndex].alias->name);
                return 0;
            }
            iassert(!isStreaming);
            iassert(snd->seek_table);

            wfx->wFormatTag = 353;
            wfx->nBlockAlign = isStereo ? 4096 : 2230;
            wfx->nSamplesPerSec = snd->frame_rate;
            wfx->nAvgBytesPerSec = 6000 * snd->channel_count;
            wfx->wBitsPerSample = 16;
            wfx->cbSize = 0;
        }
    }
    else
    {
        wfx->wFormatTag = 1;
        wfx->nBlockAlign = (snd->channel_count * wfx->wBitsPerSample) / 8;
        wfx->nSamplesPerSec = snd->frame_rate;
        wfx->nAvgBytesPerSec = wfx->nSamplesPerSec * wfx->nBlockAlign;
        wfx->wBitsPerSample = 16;
        wfx->cbSize = 21072;
    }

    XAUDIO2_BUFFER_WMA bufferWMA;
    XAUDIO2_BUFFER buffer{ 0 };

    bufferWMA.pDecodedPacketCumulativeBytes = 0;
    bufferWMA.PacketCount = 0;
    buffer.Flags = XAUDIO2_END_OF_STREAM; // final buffer, not going to queue anything else

    if (snd->format == SND_ASSET_FORMAT_WMA)
    {
        bufferWMA.PacketCount = snd->seek_table_count;
        bufferWMA.pDecodedPacketCumulativeBytes = snd->seek_table;
        buffer.AudioBytes = bufferWMA.PacketCount * wfx->nBlockAlign;
        iassert(buffer.AudioBytes <= snd->data_size);
    }
    else
    {
        buffer.AudioBytes = snd->data_size;
    }

    iassert(!buffer.pAudioData);

    buffer.pAudioData = (const unsigned __int8 *)snd->data;
    buffer.LoopCount = isLooping != 0 ? 255 : 0;

    outputVoices[0].Flags = 0;

    if (bus == 2)
    {
        masterBus = g_sd.masterBus;
    }
    else
    {
        masterBus = g_sd.novoiceBus;
    }

    outputVoices[0].pOutputVoice = masterBus;
    outputVoices[1].Flags = 0;
    outputVoices[1].pOutputVoice = g_sd.radverbBus;

    sendList.SendCount = 2;
    sendList.pSends = outputVoices;

    voiceInfo->sourceDsp = SDXA2_VoiceDspAllocate();
    effect.pEffect = (CXAPOBase*)voiceInfo->sourceDsp;
    effect.InitialState = 1;
    effect.OutputChannels = snd->channel_count;

    fxChain.EffectCount = 1;
    fxChain.pEffectDescriptors = &effect;

    voiceInfo->sourceDsp->Clear();

    hr = g_sd.xa2->CreateSourceVoice(&g_sd.voices[voiceIndex],
        isADPCM ? &AWFT.wfx : &WFXE.Format,
        0,
        2.0f,
        isStreaming ? &g_sd.streamVoices[streamVoice] : NULL,
        &sendList,
        &fxChain);
    iassert(hr == S_OK);

    if (g_sd.voices[voiceIndex])
    {
        if (isStreaming)
        {
            g_sd.streamVoices[streamVoice].bufferQueuedCount = 0;
        }
        else
        {
            hr = g_sd.voices[voiceIndex]->SubmitSourceBuffer(&buffer, snd->seek_table != 0 ? &bufferWMA : 0);
            iassert(hr == S_OK);
        }

        return 1;
    }
    else
    {
        iassert(0);
        return 0;
    }
}

void __cdecl iSND_ChannelError(int voiceIndex)
{
    const snd_alias_t *alias; // [esp+4h] [ebp-4h]

    alias = g_snd.voice[voiceIndex].alias;
    SND_LengthNotify(voiceIndex, 0);
    SND_StopVoice(voiceIndex);
    alias->soundFile->exists = 0;
}

char __cdecl SD_Init()
{
    if ( g_xaudio27 )
    {
        g_sd.deviceIndex = -1;
        g_sd.deviceGUIDValid = 0;
        memset(&g_sd.deviceGUID, 0, sizeof(g_sd.deviceGUID));
        g_sd.xa2 = 0;
        memset(&g_sd.details, 0, sizeof(g_sd.details));
        g_sd.masterVoice = 0;
        g_sd.masterVoiceDetails.CreationFlags = 0;
        g_sd.masterVoiceDetails.InputChannels = 0;
        g_sd.masterVoiceDetails.InputSampleRate = 0;
        g_sd.masterBus = 0;
        memset(&g_sd.masterParams, 0, sizeof(g_sd.masterParams));
        g_sd.novoiceBus = 0;
        memset(&g_sd.novoiceParams, 0, sizeof(g_sd.novoiceParams));
        g_sd.radverbBus = 0;
        memset(&g_sd.radverbParams, 0, sizeof(g_sd.radverbParams));
        memset(g_sd.voices, 0, sizeof(g_sd.voices));
        memset(&g_sd.perfData, 0, sizeof(g_sd.perfData));

        SDXA2_VoiceDspAssertUnused();
        if ( SD_XAudio2Init() )
        {
            SND_InitMasterVoice();
            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        Com_Error(ERR_DROP, "Cannot run with sound built on wrong version of XDK");
        return 0;
    }
}

void SDXA2_VoiceDspAssertUnused()
{
    unsigned int i; // [esp+8h] [ebp-4h]

    for (i = 0; i < 148; ++i)
    {
        DWORD count = g_sd.voiceDsp[i].AddRef();
        iassert(count == 2);
        count = g_sd.voiceDsp[i].Release();
        iassert(count == 1);
    }
}

bool __cdecl SD_XAudio2Init()
{
    HRESULT hr; // [esp+28h] [ebp-Ch]
    unsigned int debug; // [esp+2Ch] [ebp-8h]

    if (g_sd.xa2)
    {
        return 0;
    }

    debug = 0;
    // The dvar and the device list survive an SND restart; only register them once.
    if ( !sd_xa2_num_devices )
        sd_xa2_num_devices = _Dvar_RegisterInt("sd_xa2_num_devices", 0, 0, 16, 0, "Number of xaudio2 devices");
    // Issue 1: every quiet Options -> Sound rescan prints one cadence line when this is on.
    if ( !s_sdDevscanTrace )
        s_sdDevscanTrace = _Dvar_RegisterBool("bo1_snd_devscan_trace", false, 0,
            "Log every Options -> Sound device rescan - measurement only");
    // Enumerates on the first start and rescans on every snd_restart, so a device that was
    // plugged in (or unplugged) since the last start is reflected without an engine restart.
    SD_XAudio2EnumerateDevices();
    if ( sd_xa2_num_devices->current.integer )
    {
        hr = XAudio2Create(&g_sd.xa2, debug, XAUDIO2_ANY_PROCESSOR);
        iassert(hr == S_OK);
        SD_SwitchDevice();
    }
    sd_xa2_can_switch_device = _Dvar_RegisterBool("sd_can_switch_device", sd_xa2_num_devices->current.integer != 0, 0x40u, "Allow Switching sound device");
    return g_sd.xa2 != 0;
}

// Task 22: parse the endpoint GUID out of an XAudio2 DeviceID string. XAudio2's DeviceID is
// "{0.0.0.00000000}.{endpoint-guid}", and the helper walks to the first parsable GUID.
static bool SD_XAudio2ParseDeviceGUID(const wchar_t *deviceId, _GUID *guid, char *text, int textSize)
{
    if ( !deviceId || !guid || !text || textSize <= 0 )
        return false;
    text[0] = 0;
    return SD_XAudio2GetDeviceGUID((wchar_t *)deviceId, guid, text, textSize) != 0;
}

static const char *SD_XAudio2DeviceNameA(const WCHAR *name, char *buffer, int size)
{
    char utf8[1024];

    if ( buffer && size > 0 )
    {
        buffer[0] = 0;
        if ( name && name[0] )
        {
            if ( WideCharToMultiByte(CP_UTF8, 0, name, -1, utf8, sizeof(utf8), 0, 0) > 0 )
                Str_FoldToAscii(utf8, buffer, size);
        }
    }
    return (buffer && buffer[0]) ? buffer : "?";
}

// Task 22: XAudio2's device indices are positions in a live list. The list reorders when the
// default endpoint or the set of endpoints changes (LocalSystem state), so an index cached at
// startup can point at a different physical device after a plug/unplug or default change.
// Resolve the endpoint by its stable DeviceID GUID every time one is opened.
static int SD_XAudio2FindDeviceIndex(const _GUID *want, XAUDIO2_DEVICE_DETAILS *outDetails, unsigned int *outCount)
{
    unsigned int count = 0;

    if ( !g_sd.xa2 || !want )
        return -1;
    if ( FAILED(g_sd.xa2->GetDeviceCount(&count)) )
        return -1;
    if ( outCount )
        *outCount = count;
    for ( unsigned int i = 0; i < count; ++i )
    {
        XAUDIO2_DEVICE_DETAILS details;
        _GUID guid;
        char text[256];

        memset(&details, 0, sizeof(details));
        memset(&guid, 0, sizeof(guid));
        if ( FAILED(g_sd.xa2->GetDeviceDetails(i, &details)) )
            continue;
        if ( !SD_XAudio2ParseDeviceGUID(details.DeviceID, &guid, text, sizeof(text)) )
            continue;
        if ( !memcmp(&guid, want, sizeof(_GUID)) )
        {
            if ( outDetails )
                *outDetails = details;
            return (int)i;
        }
    }
    return -1;
}

static int SD_FindListIndexByGUIDText(const char *guidText, int count)
{
    if ( !guidText || !guidText[0] )
        return -1;
    for ( int i = 0; i < count; ++i )
    {
        if ( sd_xa2_device_guids[i][0] && !I_stricmp(guidText, sd_xa2_device_guids[i]) )
            return i;
    }
    return -1;
}

static int SD_FindListIndexByGUIDValue(const _GUID *guid, int count)
{
    for ( int i = 0; i < count; ++i )
    {
        if ( !memcmp(&sd_deviceGUIDs[i], guid, sizeof(_GUID)) )
            return i;
    }
    return -1;
}

// Truncated names are written back into sd_xa2_device_names[] by the menu, so match a saved
// name as a prefix of the new full name as well as an exact string.
static int SD_FindListIndexByName(const char *name, int count)
{
    int len;

    if ( !name || !name[0] )
        return -1;
    for ( int i = 0; i < count; ++i )
    {
        if ( !I_stricmp(name, sd_xa2_device_names[i]) )
            return i;
    }
    len = (int)strlen(name);
    for ( int i = 0; i < count; ++i )
    {
        if ( !I_strnicmp(name, sd_xa2_device_names[i], len) )
            return i;
    }
    return -1;
}

// Issue 1: pure array-based resolver, shared by the full rescan and the quiet menu refresh.
// Exact GUID text first, then the display name (exact, then the truncated prefix the menu
// wrote), then the caller's fallback. Each dvar passes its own identity, so a dvar never
// inherits another dvar's device through the name chain.
static int SD_BO1ResolveDeviceIndex(const char *guidText, const char *name,
    const char *const *newGuids, const char *const *newNames, int newCount, int fallbackIndex)
{
    int len;

    if ( guidText && guidText[0] )
    {
        for ( int i = 0; i < newCount; ++i )
        {
            if ( newGuids[i][0] && !I_stricmp(guidText, newGuids[i]) )
                return i;
        }
    }
    if ( name && name[0] )
    {
        for ( int i = 0; i < newCount; ++i )
        {
            if ( newNames[i][0] && !I_stricmp(name, newNames[i]) )
                return i;
        }
        len = (int)strlen(name);
        for ( int i = 0; i < newCount; ++i )
        {
            if ( newNames[i][0] && !I_strnicmp(name, newNames[i], len) )
                return i;
        }
    }
    if ( fallbackIndex >= 0 && fallbackIndex < newCount )
        return fallbackIndex;
    return -1;
}

// Issue 1: exercise the resolver on local synthetic tables, so add/remove/reorder coverage
// needs no hardware and no live XAudio2 object.
static void SD_BO1SelfTestCount(const char *name, bool ok, int *pass, int *total)
{
    ++*total;
    if ( ok )
    {
        ++*pass;
        Com_Printf(0, "bo1_snd_selftest: PASS %s\n", name);
    }
    else
    {
        Com_Printf(0, "bo1_snd_selftest: FAIL %s\n", name);
    }
}

void SD_BO1RemapSelfTest()
{
    const char *sameGuids[] = { "{g1}", "{g2}", "{g3}" };
    const char *sameNames[] = { "Speakers", "Headphones", "HDMI" };
    const char *insertGuids[] = { "{g0}", "{g1}", "{g2}", "{g3}" };
    const char *insertNames[] = { "USB", "Speakers", "Headphones", "HDMI" };
    const char *removeGuids[] = { "{g2}", "{g3}" };
    const char *removeNames[] = { "Headphones", "HDMI" };
    const char *goneGuids[] = { "{g2}" };
    const char *goneNames[] = { "Headphones" };
    const char *splitGuids[] = { "{g1}", "{g2}", "{g3}" };
    const char *splitNames[] = { "Speakers", "Headphones", "HDMI" };
    const char *dupGuids[] = { "{ga}", "{gb}" };
    const char *dupNames[] = { "Same", "Same" };
    const char *truncGuids[] = { "", "" };
    const char *truncNames[] = { "Headphones (Realtek High Definition Audio)",
                                 "Speakers (Realtek High Definition Audio)" };
    const char *emptyGuids[] = { "" };
    const char *emptyNames[] = { "" };
    bool both;
    int pass, total;

    pass = 0;
    total = 0;
    SD_BO1SelfTestCount("unchanged list keeps the selection",
        SD_BO1ResolveDeviceIndex("{g2}", "Headphones", sameGuids, sameNames, 3, 0) == 1,
        &pass, &total);
    SD_BO1SelfTestCount("inserted device remaps by GUID",
        SD_BO1ResolveDeviceIndex("{g2}", "Headphones", insertGuids, insertNames, 4, 0) == 2,
        &pass, &total);
    SD_BO1SelfTestCount("removed device before the selection",
        SD_BO1ResolveDeviceIndex("{g2}", "Headphones", removeGuids, removeNames, 2, 0) == 0,
        &pass, &total);
    SD_BO1SelfTestCount("selected device removed falls back",
        SD_BO1ResolveDeviceIndex("{g1}", "Speakers", goneGuids, goneNames, 1, 0) == 0,
        &pass, &total);
    both = SD_BO1ResolveDeviceIndex("{g1}", "Speakers", splitGuids, splitNames, 3, 0) == 0
        && SD_BO1ResolveDeviceIndex("{g3}", "HDMI", splitGuids, splitNames, 3, 1) == 2;
    SD_BO1SelfTestCount("engine and UI on different devices both remap", both, &pass, &total);
    SD_BO1SelfTestCount("duplicate names are decided by GUID",
        SD_BO1ResolveDeviceIndex("{gb}", "Same", dupGuids, dupNames, 2, 0) == 1,
        &pass, &total);
    SD_BO1SelfTestCount("truncated name without GUID uses the prefix",
        SD_BO1ResolveDeviceIndex("", "Headphones (Re", truncGuids, truncNames, 2, 1) == 0,
        &pass, &total);
    SD_BO1SelfTestCount("empty new list has no index",
        SD_BO1ResolveDeviceIndex("{g1}", "Speakers", emptyGuids, emptyNames, 0, 0) == -1,
        &pass, &total);
    Com_Printf(0, "bo1_snd_selftest: %d/%d pass\n", pass, total);
}

// Issue 1: one scan, two modes. quiet=false is the boot / snd_restart path and keeps today's
// behavior (a temporary IXAudio2, a test mastering voice per device, one log line per device).
// quiet=true is the Options -> Sound refresh: it reuses the live engine, never creates a voice,
// never calls SD_SwitchDevice, and logs only when the list or a selection changed.
static char SD_XAudio2ScanDevices(bool quiet)
{
    int n;
    int defaultDevice;
    int multimediaDevice;
    int consoleDevice;
    int globalDevice;
    int gameDevice;
    int oldCount;
    int oldSelected;
    int oldGuid;
    int oldName;
    int oldUi;
    unsigned int deviceIndex;
    unsigned int rawDeviceCount;
    unsigned int deviceCount;
    HRESULT hr;
    IXAudio2 *xa2;
    char newNames[16][256];
    char newGuids[16][256];
    _GUID newGuidValues[16];
    int newIndices[16];
    int newRoles[16];
    char keepGuid[256];
    char keepNameGuid[256];
    char keepName[256];
    char keepUiGuid[256];
    char keepUiName[256];
    bool first;
    bool listChanged;

    keepGuid[0] = 0;
    keepNameGuid[0] = 0;
    keepName[0] = 0;
    keepUiGuid[0] = 0;
    keepUiName[0] = 0;
    oldCount = sd_xa2_num_devices ? sd_xa2_num_devices->current.integer : 0;
    oldSelected = 0;
    oldGuid = -1;
    oldName = -1;
    oldUi = -1;
    first = (sd_xa2_device_guid == 0);
    if ( !first )
    {
        int gi = sd_xa2_device_guid->current.integer;
        int ni = sd_xa2_device_name ? sd_xa2_device_name->current.integer : -1;
        int ui = ui_sd_xa2_device_name ? ui_sd_xa2_device_name->current.integer : -1;

        // Issue 1: capture each dvar's own GUID text before the arrays are overwritten. The name
        // is only a fallback, and the UI index is remapped on its own so a pending menu choice
        // survives a scan.
        oldSelected = gi;
        oldGuid = gi;
        oldName = ni;
        oldUi = ui;
        if ( gi >= 0 && gi < oldCount )
            I_strncpyz(keepGuid, sd_xa2_device_guids[gi], sizeof(keepGuid));
        if ( ni >= 0 && ni < oldCount )
        {
            I_strncpyz(keepNameGuid, sd_xa2_device_guids[ni], sizeof(keepNameGuid));
            I_strncpyz(keepName, sd_xa2_device_names[ni], sizeof(keepName));
        }
        if ( ui >= 0 && ui < oldCount )
        {
            I_strncpyz(keepUiGuid, sd_xa2_device_guids[ui], sizeof(keepUiGuid));
            I_strncpyz(keepUiName, sd_xa2_device_names[ui], sizeof(keepUiName));
        }
    }

    memset(newNames, 0, sizeof(newNames));
    memset(newGuids, 0, sizeof(newGuids));
    memset(newGuidValues, 0, sizeof(newGuidValues));
    for ( n = 0; n < sd_max_num_devices; ++n )
    {
        newIndices[n] = -1;
        newRoles[n] = 0;
    }
    n = 0;
    defaultDevice = 0;
    multimediaDevice = -1;
    consoleDevice = -1;
    globalDevice = -1;
    gameDevice = -1;

    xa2 = 0;
    if ( quiet )
    {
        // Issue 1: reuse the live engine. Nothing here may create, release or restart audio.
        if ( !g_sd.xa2 )
            return 0;
        xa2 = g_sd.xa2;
    }
    else
    {
        CoInitializeEx(0, 0);
        hr = XAudio2Create(&xa2, 0, XAUDIO2_ANY_PROCESSOR);
        if ( FAILED(hr) )
        {
            Com_Printf(0, "bo1_snd: XAudio2Create for device enumeration failed (hr 0x%08x); keeping the previous device list\n", (unsigned int)hr);
            if ( sd_xa2_num_devices )
                Dvar_SetInt((dvar_s *)sd_xa2_num_devices, 0);
            return 0;
        }
    }

    rawDeviceCount = 0;
    hr = xa2->GetDeviceCount(&rawDeviceCount);
    if ( SUCCEEDED(hr) )
    {
        if ( rawDeviceCount >= sd_max_num_devices )
            deviceCount = sd_max_num_devices;
        else
            deviceCount = rawDeviceCount;
        if ( quiet )
        {
            // Issue 1: report the cap only when its state changes.
            bool capped = rawDeviceCount >= sd_max_num_devices;

            if ( capped != s_sdLastCapped )
            {
                if ( capped )
                    Com_Printf(0, "bo1_snd: menu rescan: %u device(s); list capped at %d\n", rawDeviceCount, sd_max_num_devices);
                else
                    Com_Printf(0, "bo1_snd: menu rescan: %u device(s); list no longer capped at %d\n", rawDeviceCount, sd_max_num_devices);
                s_sdLastCapped = capped;
            }
        }
        else
        {
            Com_Printf(0, "bo1_snd: XAudio2 reports %u device(s)\n", rawDeviceCount);
        }
        for ( deviceIndex = 0; deviceIndex < deviceCount; ++deviceIndex )
        {
            XAUDIO2_DEVICE_DETAILS details;
            char nameA[256];
            bool usable;

            memset(&details, 0, sizeof(details));
            hr = xa2->GetDeviceDetails(deviceIndex, &details);
            if ( FAILED(hr) )
            {
                if ( !quiet )
                {
                    Com_Printf(0, "bo1_snd: GetDeviceDetails(%u) failed (hr 0x%08x); skipped\n", deviceIndex, (unsigned int)hr);
                }
                else if ( !s_sdQuietDetailFailLogged )
                {
                    Com_Printf(0, "bo1_snd: menu rescan: GetDeviceDetails(%u) failed (hr 0x%08x); keeping the previous list\n",
                        deviceIndex, (unsigned int)hr);
                    s_sdQuietDetailFailLogged = true;
                }
                continue;
            }
            SD_XAudio2GetDeviceGUID(details.DeviceID, &newGuidValues[n], newGuids[n], 256);
            SD_XAudio2DeviceNameA(details.DisplayName, newNames[n], 256);
            if ( !quiet )
            {
                Com_Printf(0, "bo1_snd: XAudio2 device %u role=0x%x '%s' guid %s\n",
                    deviceIndex, details.Role, newNames[n], newGuids[n]);
                usable = SD_XAudio2CheckDevice(xa2, &details, deviceIndex) != 0;
                if ( !usable )
                {
                    // Task 22: do not hide a device because one test voice failed. A busy or
                    // resetting endpoint is often fine a moment later, and the open path retries.
                    Com_Printf(0, "bo1_snd: mastering-voice test failed for XAudio2 device %u '%s'; keeping it in the list\n",
                        deviceIndex, SD_XAudio2DeviceNameA(details.DisplayName, nameA, sizeof(nameA)));
                }
            }
            newIndices[n] = (int)deviceIndex;
            newRoles[n] = details.Role;
            if ( multimediaDevice < 0 && (details.Role & DefaultMultimediaDevice) )
                multimediaDevice = n;
            if ( consoleDevice < 0 && (details.Role & DefaultConsoleDevice) )
                consoleDevice = n;
            if ( globalDevice < 0 && details.Role == GlobalDefaultDevice )
                globalDevice = n;
            if ( gameDevice < 0 && (details.Role & DefaultGameDevice) )
                gameDevice = n;
            ++n;
        }

        if ( n > 0 )
        {
            // Task 22 follow-up: follow the Windows default multimedia endpoint (the one Settings
            // -> System -> Sound shows as "Default"), not only a device that is default for every
            // role (GlobalDefaultDevice 0xf is rare when the communications device is separate).
            // Fall back to console, game, then the first device. A quiet scan resolves the roles
            // without the per-scan log lines.
            if ( multimediaDevice >= 0 )
            {
                defaultDevice = multimediaDevice;
                if ( !quiet )
                    Com_Printf(0, "bo1_snd: Windows default device (multimedia role 0x%x): list %d '%s'\n",
                        newRoles[defaultDevice], defaultDevice, newNames[defaultDevice]);
            }
            else if ( consoleDevice >= 0 )
            {
                defaultDevice = consoleDevice;
                if ( !quiet )
                    Com_Printf(0, "bo1_snd: Windows default device (console role 0x%x): list %d '%s'\n",
                        newRoles[defaultDevice], defaultDevice, newNames[defaultDevice]);
            }
            else if ( globalDevice >= 0 )
            {
                defaultDevice = globalDevice;
                if ( !quiet )
                    Com_Printf(0, "bo1_snd: Windows default device (global role 0x%x): list %d '%s'\n",
                        newRoles[defaultDevice], defaultDevice, newNames[defaultDevice]);
            }
            else if ( gameDevice >= 0 )
            {
                defaultDevice = gameDevice;
                if ( !quiet )
                    Com_Printf(0, "bo1_snd: Windows default device (game role 0x%x): list %d '%s'\n",
                        newRoles[defaultDevice], defaultDevice, newNames[defaultDevice]);
            }
            else
            {
                defaultDevice = 0;
                if ( !quiet )
                    Com_Printf(0, "bo1_snd: no Windows default role; using the first XAudio2 device, list 0 '%s'\n",
                        newNames[0]);
            }
        }
    }
    else
    {
        if ( quiet )
        {
            // Issue 1: a failed count keeps the previous list, the count dvar and the domains.
            if ( !s_sdQuietScanFailedLogged )
            {
                Com_Printf(0, "bo1_snd: menu rescan: GetDeviceCount failed (hr 0x%08x); keeping the previous list of %d\n",
                    (unsigned int)hr, oldCount);
                s_sdQuietScanFailedLogged = true;
            }
            return 0;
        }
        Com_Printf(0, "bo1_snd: GetDeviceCount failed (hr 0x%08x); keeping the previous device list\n", (unsigned int)hr);
    }
    if ( !quiet )
        xa2->Release();

    if ( quiet && n == 0 )
    {
        // Issue 1: an empty or failed quiet scan must not zero the live list.
        if ( !s_sdQuietScanFailedLogged )
        {
            Com_Printf(0, "bo1_snd: menu rescan: no XAudio2 devices visible; keeping the previous list of %d\n", oldCount);
            s_sdQuietScanFailedLogged = true;
        }
        return 0;
    }

    if ( n == 0 && !first )
    {
        // One empty scan (the endpoint service still starting) must not destroy a valid list.
        Com_Printf(0, "bo1_snd: no XAudio2 devices visible; keeping the previous list of %d\n", oldCount);
        if ( sd_xa2_num_devices )
            Dvar_SetInt((dvar_s *)sd_xa2_num_devices, 0);
        return 1;
    }

    s_sdXAudio2WindowsDefaultListIndex = (n > 0) ? defaultDevice : -1;

    listChanged = false;
    if ( n > 0 )
    {
        // Issue 1: compare before overwriting, so a quiet scan can log one summary line only.
        listChanged = (n != oldCount);
        for ( int i = 0; i < n; ++i )
        {
            if ( !listChanged
                && ( I_stricmp(sd_xa2_device_names[i], newNames[i]) || I_stricmp(sd_xa2_device_guids[i], newGuids[i]) ) )
                listChanged = true;
        }
        for ( int i = 0; i < n; ++i )
        {
            memcpy(sd_xa2_device_names[i], newNames[i], 256);
            memcpy(sd_xa2_device_guids[i], newGuids[i], 256);
            sd_deviceGUIDs[i] = newGuidValues[i];
            sd_xa2_device_indices[i] = newIndices[i];
            sd_xa2_devices_value_list[i] = sd_xa2_device_names[i];
            sd_xa2_device_guids_value_list[i] = sd_xa2_device_guids[i];
        }
        if ( n < sd_max_num_devices )
        {
            sd_xa2_devices_value_list[n] = 0;
            sd_xa2_device_guids_value_list[n] = 0;
        }
    }

    if ( sd_xa2_num_devices )
        Dvar_SetInt((dvar_s *)sd_xa2_num_devices, n);
    s_sdQuietScanFailedLogged = false;

    if ( first )
    {
        sd_xa2_device_guid = _Dvar_RegisterEnum(
                                                     "sd_xa2_device_guid",
                                                     sd_xa2_device_guids_value_list,
                                                     defaultDevice,
                                                     1u,
                                                     "prefered audio device");
        sd_xa2_device_name = _Dvar_RegisterEnum(
                                                     "sd_xa2_device_name",
                                                     sd_xa2_devices_value_list,
                                                     sd_xa2_device_guid->current.integer,
                                                     0,
                                                     "Available Sound devices");
        // Task 15: the SP Options -> Audio dropdown (options_sound/123) is bound to this dvar and the
        // menu's onOpen/Apply scripts copy between it and sd_xa2_device_name. It is the same enum list.
        ui_sd_xa2_device_name = _Dvar_RegisterEnum(
                                                     "ui_sd_xa2_device_name",
                                                     sd_xa2_devices_value_list,
                                                     sd_xa2_device_guid->current.integer,
                                                     0,
                                                     "UI selected sound device");
    }
    else if ( quiet )
    {
        dvar_s *guidDvar = (dvar_s *)sd_xa2_device_guid;
        dvar_s *nameDvar = (dvar_s *)sd_xa2_device_name;
        dvar_s *uiDvar = (dvar_s *)ui_sd_xa2_device_name;
        const char *guidPtrs[16];
        const char *namePtrs[16];
        int guidIndex, nameIndex, uiIndex, engineIndex;

        // The enum domains keep a pointer to the value-list arrays (domain.integer.max aliases
        // the strings pointer), so only stringCount is written.
        guidDvar->domain.enumeration.stringCount = n;
        nameDvar->domain.enumeration.stringCount = n;
        uiDvar->domain.enumeration.stringCount = n;

        for ( int i = 0; i < n; ++i )
        {
            guidPtrs[i] = newGuids[i];
            namePtrs[i] = newNames[i];
        }

        // Issue 1: each dvar follows its own endpoint by GUID. The UI fallback is the resolved
        // engine index, so a pending menu choice is never reset just because the list moved.
        guidIndex = SD_BO1ResolveDeviceIndex(keepGuid, 0, guidPtrs, namePtrs, n, defaultDevice);
        nameIndex = SD_BO1ResolveDeviceIndex(keepNameGuid, keepName, guidPtrs, namePtrs, n, defaultDevice);
        engineIndex = (nameIndex >= 0) ? nameIndex : guidIndex;
        uiIndex = SD_BO1ResolveDeviceIndex(keepUiGuid, keepUiName, guidPtrs, namePtrs, n, engineIndex);

        if ( guidIndex < 0 || guidIndex >= n )
            guidIndex = 0;
        if ( nameIndex < 0 || nameIndex >= n )
            nameIndex = 0;
        if ( uiIndex < 0 || uiIndex >= n )
            uiIndex = 0;

        if ( s_sdDevscanTrace && s_sdDevscanTrace->current.enabled )
            Com_Printf(0, "bo1_snd: menu rescan: %d device(s)\n", n);
        if ( listChanged )
            Com_Printf(0, "bo1_snd: menu rescan: device list changed: %d device(s)\n", n);
        if ( guidIndex != oldGuid )
            Com_Printf(0, "bo1_snd: sd_xa2_device_guid: '%s' moved %d -> %d\n",
                newNames[guidIndex], oldGuid, guidIndex);
        if ( nameIndex != oldName )
            Com_Printf(0, "bo1_snd: sd_xa2_device_name: '%s' moved %d -> %d\n",
                newNames[nameIndex], oldName, nameIndex);
        if ( uiIndex != oldUi )
            Com_Printf(0, "bo1_snd: ui_sd_xa2_device_name: '%s' moved %d -> %d\n",
                newNames[uiIndex], oldUi, uiIndex);

        Dvar_SetIntIfChanged(guidDvar, guidIndex);
        Dvar_SetIntIfChanged(nameDvar, nameIndex);
        Dvar_SetIntIfChanged(uiDvar, uiIndex);
    }
    else
    {
        dvar_s *guidDvar = (dvar_s *)sd_xa2_device_guid;
        dvar_s *nameDvar = (dvar_s *)sd_xa2_device_name;
        dvar_s *uiDvar = (dvar_s *)ui_sd_xa2_device_name;
        int keepIndex;

        // The enum domains keep a pointer to the value-list arrays, so only the count changes.
        guidDvar->domain.enumeration.stringCount = n;
        nameDvar->domain.enumeration.stringCount = n;
        uiDvar->domain.enumeration.stringCount = n;

        keepIndex = SD_FindListIndexByGUIDText(keepGuid, n);
        if ( keepIndex < 0 && keepName[0] )
            keepIndex = SD_FindListIndexByName(keepName, n);
        if ( keepIndex < 0 && keepUiName[0] )
            keepIndex = SD_FindListIndexByName(keepUiName, n);
        if ( keepIndex < 0 )
            keepIndex = (defaultDevice >= 0 && defaultDevice < n) ? defaultDevice : 0;

        if ( (keepGuid[0] || keepName[0]) && keepIndex != oldSelected )
            Com_Printf(0, "bo1_snd: device list rescanned: '%s' is now index %d (was %d)\n",
                sd_xa2_device_names[keepIndex], keepIndex, oldSelected);
        else
            Com_Printf(0, "bo1_snd: device list rescanned: %d device(s)\n", n);

        if ( (keepGuid[0] || keepName[0]) && keepIndex != defaultDevice )
            Com_Printf(0, "bo1_snd: saved device '%s' (list %d) overrides the Windows default '%s' (list %d)\n",
                sd_xa2_device_names[keepIndex], keepIndex,
                sd_xa2_device_names[defaultDevice], defaultDevice);

        Dvar_SetInt(guidDvar, keepIndex);
        Dvar_SetInt(nameDvar, keepIndex);
        Dvar_SetInt(uiDvar, keepIndex);
    }
    return 1;
}

// Issue 1: the boot and snd_restart entry point. Unchanged behavior.
char __cdecl SD_XAudio2EnumerateDevices()
{
    return SD_XAudio2ScanDevices(false);
}

// Issue 1: called from CL_BO1ObserveSoundUI while Options -> Sound is open. Quiet: no audio restart.
void SD_BO1RefreshAudioDevices()
{
    SD_XAudio2ScanDevices(true);
}

// Task 15: parse the Options -> Audio dropdown value into an engine device index. Returns false when
// the dvar is missing or holds a value outside the current device list.
static bool SD_BO1ParseUIDevice(int *wanted)
{
    const dvar_t *ui = Dvar_FindVar("ui_sd_xa2_device_name");
    int count, value;

    if ( !ui || !sd_xa2_device_name || !sd_xa2_num_devices )
        return false;
    count = sd_xa2_num_devices->current.integer;
    if ( count <= 0 )
        return false;
    value = -1;
    if ( ui->type == DVAR_TYPE_ENUM || ui->type == DVAR_TYPE_INT )
        value = ui->current.integer;
    else if ( ui->type == DVAR_TYPE_STRING )
        value = Dvar_StringToEnum(&sd_xa2_device_name->domain, ui->current.string);
    if ( value < 0 || value >= count )
        return false;
    *wanted = value;
    return true;
}

// Task 15: true when the UI dropdown holds a valid device other than the engine dvar's. The menu
// drivers poll this while options_sound is open, so only an actual menu change becomes pending.
bool SD_BO1UIDeviceDiffers()
{
    int wanted;

    if ( !SD_BO1ParseUIDevice(&wanted) )
        return false;
    return wanted != sd_xa2_device_name->current.integer;
}

// Task 15: copy a pending menu selection into sd_xa2_device_name before SND restarts. An invalid or
// stale value keeps the current device and is logged.
bool SD_BO1SyncDeviceFromUI()
{
    int wanted, current;

    if ( !SD_BO1ParseUIDevice(&wanted) )
    {
        Com_Printf(0, "bo1_snd: ui_sd_xa2_device_name has no valid device; keeping the current output\n");
        return false;
    }
    current = sd_xa2_device_name->current.integer;
    if ( current < 0 || current >= sd_xa2_num_devices->current.integer )
        current = 0;
    if ( wanted == current )
        return false;
    Com_Printf(0, "bo1_snd: UI selected device %d '%s' (engine had %d '%s')\n", wanted,
        sd_xa2_devices_value_list[wanted], current, sd_xa2_devices_value_list[current]);
    Dvar_SetInt((dvar_s *)sd_xa2_device_name, wanted);
    return true;
}

char __cdecl SD_XAudio2GetDeviceGUID(wchar_t *inGUID, _GUID *guid, char *outGUID, int size)
{
    while ( *inGUID )
    {
        if ( !CLSIDFromString(inGUID, guid) )
        {
            WideCharToMultiByte(0, 0, inGUID, -1, outGUID, size, 0, 0);
            return 1;
        }
        ++inGUID;
    }
    return 0;
}

char __cdecl SD_XAudio2CheckDevice(
                IXAudio2 *pXAudio2,
                const XAUDIO2_DEVICE_DETAILS *deviceDetails,
                unsigned int deviceIndex)
{
    IXAudio2MasteringVoice *testVoice; // [esp+4h] [ebp-Ch] BYREF
    HRESULT hr; // [esp+8h] [ebp-8h]
    HRESULT hrRetry;
    unsigned int nChannels; // [esp+Ch] [ebp-4h]
    char nameA[256];

    if (deviceDetails->OutputFormat.Format.nChannels < 2u)
    {
        Com_Printf(0, "bo1_snd: XAudio2 device %u '%s' reports %u channel(s); not usable for stereo output\n",
            deviceIndex, SD_XAudio2DeviceNameA(deviceDetails->DisplayName, nameA, sizeof(nameA)),
            deviceDetails->OutputFormat.Format.nChannels);
        return 0;
    }
    nChannels = deviceDetails->OutputFormat.Format.nChannels <= 8u ? 0 : 8;
    testVoice = 0;
    hr = pXAudio2->CreateMasteringVoice(&testVoice, nChannels, 48000u, 0, deviceIndex, 0);
    if ( FAILED(hr) )
    {
        // Task 22: retry at the endpoint's native rate (44.1 kHz, 96 kHz, ...) instead of only
        // covering the >48 kHz case. Log both failures so a hidden device is never silent again.
        testVoice = 0;
        hrRetry = pXAudio2->CreateMasteringVoice(&testVoice, nChannels, 0, 0, deviceIndex, 0);
        if ( FAILED(hrRetry) )
        {
            Com_Printf(0, "bo1_snd: mastering-voice test failed for XAudio2 device %u '%s' (native %u Hz, %u ch): 0x%08x, retry 0x%08x\n",
                deviceIndex, SD_XAudio2DeviceNameA(deviceDetails->DisplayName, nameA, sizeof(nameA)),
                deviceDetails->OutputFormat.Format.nSamplesPerSec,
                deviceDetails->OutputFormat.Format.nChannels,
                (unsigned int)hr, (unsigned int)hrRetry);
            return 0;
        }
    }
    testVoice->DestroyVoice();
    return 1;
}

void SD_SwitchDevice()
{
    int listIndex; // [esp+0h] [ebp-4h]
    int deviceIndex;
    int deviceCount;
    unsigned int liveCount;
    XAUDIO2_DEVICE_DETAILS actual;
    char actualName[256];
    char actualGuid[256];
    _GUID actualGuidValue;
    bool haveActual;

    if ( !sd_xa2_num_devices || !sd_xa2_num_devices->current.integer )
        return;
    iassert(g_sd.xa2);
    if ( !g_sd.xa2 )
        return;
    deviceCount = sd_xa2_num_devices->current.integer;
    listIndex = sd_xa2_device_guid->current.integer;
    if ( listIndex < 0 || listIndex >= deviceCount )
    {
        Com_Printf(0, "bo1_snd: device list index %d is outside 0..%d; using the default device\n",
            listIndex, deviceCount - 1);
        listIndex = 0;
        Dvar_SetInt((dvar_s *)sd_xa2_device_guid, 0);
    }

    memset(&actual, 0, sizeof(actual));
    haveActual = false;
    deviceIndex = SD_XAudio2FindDeviceIndex(&sd_deviceGUIDs[listIndex], &actual, &liveCount);
    if ( deviceIndex >= 0 )
    {
        // Task 22: XAudio2's indices are positions in a live list. The GUID is the stable
        // identity, so use the index the endpoint has *now*, not the one cached at startup.
        if ( deviceIndex != sd_xa2_device_indices[listIndex] )
            Com_Printf(0, "bo1_snd: XAudio2 list moved: '%s' is now index %d (cached %d); using the live index\n",
                sd_xa2_device_names[listIndex], deviceIndex, sd_xa2_device_indices[listIndex]);
        sd_xa2_device_indices[listIndex] = deviceIndex;
        haveActual = true;
    }
    else
    {
        Com_Printf(0, "bo1_snd: selected device %d '%s' guid %s is not in XAudio2's live list; falling back\n",
            listIndex, sd_xa2_device_names[listIndex], sd_xa2_device_guids[listIndex]);
        deviceIndex = -1;
        liveCount = 0;
        if ( SUCCEEDED(g_sd.xa2->GetDeviceCount(&liveCount)) )
        {
            // Prefer the endpoint Windows has as the multimedia default.
            for ( unsigned int i = 0; i < liveCount; ++i )
            {
                XAUDIO2_DEVICE_DETAILS details;

                memset(&details, 0, sizeof(details));
                if ( FAILED(g_sd.xa2->GetDeviceDetails(i, &details)) )
                    continue;
                if ( details.Role == GlobalDefaultDevice )
                {
                    actual = details;
                    deviceIndex = (int)i;
                    break;
                }
            }
            if ( deviceIndex < 0 )
            {
                for ( unsigned int i = 0; i < liveCount; ++i )
                {
                    XAUDIO2_DEVICE_DETAILS details;

                    memset(&details, 0, sizeof(details));
                    if ( SUCCEEDED(g_sd.xa2->GetDeviceDetails(i, &details)) )
                    {
                        actual = details;
                        deviceIndex = (int)i;
                        break;
                    }
                }
            }
        }
        if ( deviceIndex < 0 )
        {
            Com_Printf(0, "bo1_snd: no usable XAudio2 device; keeping the current output\n");
            return;
        }
        haveActual = true;

        // If the fallback endpoint is in the menu list, point the dvar at it so the UI and the
        // open device agree. The name dvar keeps the user's preference for the next restart.
        memset(&actualGuidValue, 0, sizeof(actualGuidValue));
        if ( SD_XAudio2ParseDeviceGUID(actual.DeviceID, &actualGuidValue, actualGuid, sizeof(actualGuid)) )
        {
            int fallbackList = SD_FindListIndexByGUIDValue(&actualGuidValue, deviceCount);

            if ( fallbackList >= 0 )
            {
                Com_Printf(0, "bo1_snd: using list device %d '%s' instead\n",
                    fallbackList, sd_xa2_device_names[fallbackList]);
                listIndex = fallbackList;
                sd_xa2_device_indices[fallbackList] = deviceIndex;
                Dvar_SetInt((dvar_s *)sd_xa2_device_guid, fallbackList);
            }
            else
            {
                Com_Printf(0, "bo1_snd: using XAudio2 device %d which is not in the menu list\n", deviceIndex);
            }
        }
        else
        {
            Com_Printf(0, "bo1_snd: using XAudio2 device %d; its endpoint GUID could not be parsed\n", deviceIndex);
        }
    }

    if ( !haveActual || FAILED(g_sd.xa2->GetDeviceDetails(deviceIndex, &actual)) )
    {
        Com_Printf(0, "bo1_snd: XAudio2 device %d is no longer readable; keeping the current output\n", deviceIndex);
        return;
    }

    g_sd.details = actual;
    g_sd.deviceIndex = deviceIndex;
    actualGuid[0] = 0;
    memset(&g_sd.deviceGUID, 0, sizeof(g_sd.deviceGUID));
    g_sd.deviceGUIDValid = SD_XAudio2ParseDeviceGUID(actual.DeviceID, &g_sd.deviceGUID, actualGuid, sizeof(actualGuid)) ? 1 : 0;

    if ( s_sdXAudio2WindowsDefaultListIndex >= 0
        && s_sdXAudio2WindowsDefaultListIndex < deviceCount
        && listIndex != s_sdXAudio2WindowsDefaultListIndex )
        Com_Printf(0, "bo1_snd: using saved device %d '%s'; Windows default is %d '%s'\n",
            listIndex, sd_xa2_device_names[listIndex],
            s_sdXAudio2WindowsDefaultListIndex, sd_xa2_device_names[s_sdXAudio2WindowsDefaultListIndex]);

    Com_Printf(0, "bo1_snd: active device %d/%d '%s' XAudio2 index %d '%s' guid %s\n",
        listIndex, deviceCount, sd_xa2_device_names[listIndex], deviceIndex,
        SD_XAudio2DeviceNameA(actual.DisplayName, actualName, sizeof(actualName)), actualGuid);
    R_CinematicInitSound(&g_sd.deviceGUID);
}

void SND_InitMasterVoice()
{
    unsigned int index; // [esp+8h] [ebp-11Ch]
    int i; // [esp+10h] [ebp-114h]
    HRESULT hr; // [esp+14h] [ebp-110h]
    float matrix[64]; // [esp+1Ch] [ebp-108h] BYREF
    int inputChannels; // [esp+11Ch] [ebp-8h]
    int inputSampleRate; // [esp+120h] [ebp-4h]

    inputChannels = g_sd.details.OutputFormat.Format.nChannels <= 8u ? 0 : 8;
    inputSampleRate = g_sd.details.OutputFormat.Format.nSamplesPerSec > 48000 ? 48000 : 0;

    hr = g_sd.xa2->CreateMasteringVoice(&g_sd.masterVoice, inputChannels, inputSampleRate, 0, g_sd.deviceIndex < 0 ? 0 : g_sd.deviceIndex, 0);

    // Task 15/22: an unplugged/stale device can still have details but fail to open. Retry the
    // default XAudio2 device once instead of leaving the game silent, and record the fallback
    // by its real endpoint GUID (not by a cached list position).
    if ( FAILED(hr) && g_sd.deviceIndex != 0 )
    {
        XAUDIO2_DEVICE_DETAILS details;
        _GUID guid;
        char nameA[256];
        char guidA[256];

        memset(&details, 0, sizeof(details));
        memset(&guid, 0, sizeof(guid));
        if ( SUCCEEDED(g_sd.xa2->GetDeviceDetails(0, &details)) )
        {
            int listIndex = -1;
            bool guidOk = SD_XAudio2ParseDeviceGUID(details.DeviceID, &guid, guidA, sizeof(guidA));

            Com_Printf(0, "bo1_snd: mastering voice on XAudio2 device %d failed (hr 0x%08x); retrying device 0 '%s'\n",
                g_sd.deviceIndex, (unsigned int)hr, SD_XAudio2DeviceNameA(details.DisplayName, nameA, sizeof(nameA)));
            g_sd.deviceIndex = 0;
            g_sd.details = details;
            g_sd.deviceGUID = guid;
            g_sd.deviceGUIDValid = guidOk ? 1 : 0;
            if ( guidOk )
                listIndex = SD_FindListIndexByGUIDValue(&guid, sd_xa2_num_devices->current.integer);
            if ( listIndex >= 0 )
                Dvar_SetInt((dvar_s *)sd_xa2_device_guid, listIndex);
            inputChannels = g_sd.details.OutputFormat.Format.nChannels <= 8u ? 0 : 8;
            inputSampleRate = g_sd.details.OutputFormat.Format.nSamplesPerSec > 48000 ? 48000 : 0;
            hr = g_sd.xa2->CreateMasteringVoice(&g_sd.masterVoice, inputChannels, inputSampleRate, 0, 0, 0);
        }
    }
    if ( FAILED(hr) )
        Com_Printf(0, "bo1_snd: mastering voice failed (hr 0x%08x)\n", (unsigned int)hr);

    iassert(hr == S_OK);
    
    if ( g_sd.masterVoice )
    {
        char masterNameA[256];
        char masterGuidA[256];
        _GUID masterGuid;
        bool masterGuidOk;

        masterGuidA[0] = 0;
        memset(&masterGuid, 0, sizeof(masterGuid));
        masterGuidOk = SD_XAudio2ParseDeviceGUID(g_sd.details.DeviceID, &masterGuid, masterGuidA, sizeof(masterGuidA));
        Com_Printf(0, "bo1_snd: mastering voice ready on XAudio2 index %d '%s' guid %s\n",
            g_sd.deviceIndex, SD_XAudio2DeviceNameA(g_sd.details.DisplayName, masterNameA, sizeof(masterNameA)),
            masterGuidOk ? masterGuidA : "?");
        if ( Sys_IsHeadless() ) // p1: bo1_headless_sound (win_main.cpp) - load and mix as usual, output silence
        {
            const HRESULT hrVol = g_sd.masterVoice->SetVolume(0.0f, 0);
            Com_Printf(9, "bo1_headless_sound: mastering voice created, volume 0 (hr 0x%08x)\n", (unsigned int)hrVol);
        }
        g_sd.masterVoice->GetVoiceDetails(&g_sd.masterVoiceDetails);
        iassert(g_sd.masterVoiceDetails.InputChannels <= 8);

        g_sd.masterBus = SD_CreateBus(
                                             g_sd.masterVoiceDetails.InputChannels,
                                             g_sd.masterVoiceDetails.InputChannels,
                                             48000,
                                             3u,
                                             &g_sd.masterDsp,
                                             g_sd.masterVoice);
        g_sd.novoiceBus = SD_CreateBus(
                                                g_sd.masterVoiceDetails.InputChannels,
                                                g_sd.masterVoiceDetails.InputChannels,
                                                48000,
                                                2u,
                                                &g_sd.novoiceDsp,
                                                g_sd.masterBus);
        g_sd.radverbBus = SD_CreateBus(
                                                4u,
                                                g_sd.masterVoiceDetails.InputChannels,
                                                48000,
                                                1u,
                                                &g_sd.radverbDsp,
                                                g_sd.novoiceBus);
        iassert(g_sd.masterVoiceDetails.InputChannels <= 8);

        for ( i = 0; i < 64; ++i )
            matrix[i] = 0.0f;
        switch ( g_sd.masterVoiceDetails.InputChannels )
        {
            case 1u:
                matrix[0] = sqrtf(0.25);
                matrix[1] = matrix[0];
                matrix[2] = matrix[0];
                matrix[3] = matrix[0];
                break;
            case 2u:
            case 3u:
            case 4u:
            case 5u:
            case 7u:
                memset(matrix, 0, 12);
                matrix[3] = 1.0f;
                matrix[4] = 0.0f;
                matrix[5] = 1.0f;
                matrix[6] = 0.0f;
                matrix[7] = 0.0f;
                break;
            case 6u:
                memset(matrix, 0, 12);
                matrix[3] = 1.0f;
                matrix[4] = 0.0f;
                matrix[5] = 1.0f;
                matrix[6] = 0.0f;
                matrix[7] = 0.0f;
                matrix[16] = 1.0f;
                memset(&matrix[17], 0, 20);
                matrix[22] = 1.0f;
                matrix[23] = 0.0f;
                break;
            case 8u:
                memset(matrix, 0, 12);
                matrix[3] = 1.0f;
                matrix[4] = 0.0f;
                matrix[5] = 1.0f;
                matrix[6] = 0.0f;
                matrix[7] = 0.0f;
                matrix[16] = sqrtf(0.5);
                memset(&matrix[17], 0, 20);
                matrix[22] = matrix[16];
                matrix[23] = 0.0f;
                matrix[24] = matrix[16];
                memset(&matrix[25], 0, 20);
                matrix[30] = matrix[16];
                matrix[31] = 0.0f;
                break;
            default:
                break;
        }
        hr = g_sd.radverbBus->SetOutputMatrix(
                     g_sd.novoiceBus,
                     4u,
                     g_sd.masterVoiceDetails.InputChannels,
                     matrix,
                     0);
        iassert(hr == S_OK);
        
        Snd_SetConfigStringsBySpeakerCount(g_sd.masterVoiceDetails.InputChannels);
        for ( index = 0; index < SND_GetSpeakerConfigCount(); ++index )
        {
            if ( g_sd.masterVoiceDetails.InputChannels == Snd_GetSpeakerConfig(index)->speakerCount )
            {
                Dvar_SetInt((dvar_s *)snd_speakerConfiguration, index);
                return;
            }
        }
    }
    else
    {
        Com_PrintError(9, "Unable to initialize master voice\n");
    }
}

void SD_Shutdown()
{
    SND_ShutdownMasterVoice();
    SD_XAudio2Done();
}

void SND_ShutdownMasterVoice()
{
    g_sd.xa2->StopEngine();

    for (int i = 0; i < 74; i = i + 1)
    {
        SND_StopVoice(i);
    }

    g_sd.radverbBus->DestroyVoice();
    g_sd.radverbBus = 0;

    g_sd.novoiceBus->DestroyVoice();
    g_sd.novoiceBus = 0;

    g_sd.masterBus->DestroyVoice();
    g_sd.masterBus = 0;

    g_sd.masterVoice->DestroyVoice();
    g_sd.masterVoice = 0;

    g_sd.xa2->Release();
    g_sd.xa2 = 0;

    SDXA2_VoiceDspAssertUnused();
}

void __cdecl SD_PreUpdate()
{
    unsigned int CurrentReverb; // eax
    float v2; // xmm0_4
    float v3; // [esp+0h] [ebp-24h]
    float v4; // [esp+8h] [ebp-1Ch]
    unsigned int i; // [esp+18h] [ebp-Ch]
    const snd_radverb *radverb; // [esp+1Ch] [ebp-8h]
    const snd_master *master; // [esp+20h] [ebp-4h]

    SND_RvParamsDefault(&g_sd.radverbParams);
    CurrentReverb = SND_GetCurrentReverb();
    radverb = SND_GetRadverb(CurrentReverb);
    g_sd.radverbParams.frameRate = 48000.0f;
    if (radverb)
    {
        g_sd.radverbParams.smoothing = radverb->smoothing;
        g_sd.radverbParams.earlyTime = radverb->earlyTime;
        g_sd.radverbParams.lateTime = radverb->lateTime;
        g_sd.radverbParams.earlyGain = radverb->earlyGain;
        g_sd.radverbParams.lateGain = radverb->lateGain;
        g_sd.radverbParams.lateGainProx[3] = g_snd.proximityLateModifier[0];
        g_sd.radverbParams.lateGainProx[1] = g_snd.proximityLateModifier[1];
        g_sd.radverbParams.lateGainProx[2] = g_snd.proximityLateModifier[2];
        g_sd.radverbParams.lateGainProx[0] = g_snd.proximityLateModifier[3];
        g_sd.radverbParams.returnGain = radverb->returnGain;
        g_sd.radverbParams.earlyLpf = radverb->earlyLpf;
        g_sd.radverbParams.lateLpf = radverb->lateLpf;
        g_sd.radverbParams.inputLpf = radverb->inputLpf;
        g_sd.radverbParams.dampLpf = radverb->dampLpf;
        for (i = 0; i < 4; ++i)
            g_sd.radverbParams.wallReflect[i] = radverb->wallReflect;
        g_sd.radverbParams.dryGain = radverb->dryGain;
        g_sd.radverbParams.earlySize = radverb->earlySize;
        g_sd.radverbParams.lateSize = radverb->lateSize;
        g_sd.radverbParams.diffusion = radverb->diffusion;
        g_sd.radverbParams.delayMatrix = snd_radverb_matrix->current.color[0];
        if (SND_ActiveListenerCount() == 1)
        {
            //v2 = __libm_sse2_atan2(g_snd.listeners[0].orient.axis[0][0]);
            v2 = atan2(g_snd.listeners[0].orient.axis[0][0], g_snd.listeners[0].orient.axis[0][1]);
            if ((float)((float)(v2 + 3.1415927) - 6.2831855) < 0.0)
                v4 = v2 + 3.1415927;
            else
                v4 = 6.2831855f;
            if ((float)(0.0 - (float)(v2 + 3.1415927)) < 0.0)
                v3 = v4;
            else
                v3 = 0.0f;
            g_sd.radverbParams.angle = v3;
        }
        else
        {
            g_sd.radverbParams.angle = 0.0f;
        }
    }
    if (g_sd.radverbParams.frameRate <= 1000.0
        && !Assert_MyHandler(
            "C:\\projects_pc\\cod\\codsrc\\src\\sound\\snd_driver_xaudio2.cpp",
            1346,
            0,
            "%s",
            "g_sd.radverbParams.frameRate > 1000.0f"))
    {
        __debugbreak();
    }
    if (g_sd.radverbParams.frameRate >= 100000.0
        && !Assert_MyHandler(
            "C:\\projects_pc\\cod\\codsrc\\src\\sound\\snd_driver_xaudio2.cpp",
            1347,
            0,
            "%s",
            "g_sd.radverbParams.frameRate < 100000.0f"))
    {
        __debugbreak();
    }
    //((void(__thiscall *)(IXAudio2SubmixVoice *, IXAudio2SubmixVoice *, _DWORD, snd_rv_params *, int, _DWORD))g_sd.radverbBus->SetEffectParameters)(
    //    g_sd.radverbBus,
    //    g_sd.radverbBus,
    //    0,
    //    &g_sd.radverbParams,
    //    100,
    //    0);
    g_sd.radverbBus->SetEffectParameters(0, &g_sd.radverbParams, 100, 0);
    memset((unsigned __int8 *)&g_sd.masterParams, 0, sizeof(g_sd.masterParams));
    master = SND_GetMasterCurrent();
    g_sd.masterParams.lowE = master->lowE;
    g_sd.masterParams.lowG = master->lowG;
    g_sd.masterParams.lowF = master->lowF;
    g_sd.masterParams.lowQ = master->lowQ;
    g_sd.masterParams.peak1E = master->peak1E;
    g_sd.masterParams.peak1G = master->peak1G;
    g_sd.masterParams.peak1F = master->peak1F;
    g_sd.masterParams.peak1Q = master->peak1Q;
    g_sd.masterParams.peak2E = master->peak2E;
    g_sd.masterParams.peak2G = master->peak2G;
    g_sd.masterParams.peak2F = master->peak2F;
    g_sd.masterParams.peak2Q = master->peak2Q;
    g_sd.masterParams.hiE = master->hiE;
    g_sd.masterParams.hiG = master->hiG;
    g_sd.masterParams.hiF = master->hiF;
    g_sd.masterParams.hiQ = master->hiQ;
    g_sd.masterParams.eqG = master->eqG;
    g_sd.masterParams.limitE = master->limitE;
    g_sd.masterParams.limitPG = master->limitPG;
    g_sd.masterParams.limitMG = master->limitMG;
    g_sd.masterParams.limitT = master->limitT;
    g_sd.masterParams.limitR = master->limitR;
    g_sd.masterParams.limitTA = master->limitTA;
    g_sd.masterParams.limitTR = master->limitTR;
    g_sd.masterBus->SetEffectParameters(0, &g_sd.masterParams, 96u, 0);
    g_sd.novoiceParams.compE = 0.0;
    g_sd.novoiceParams.compPG = 0.0;
    g_sd.novoiceParams.compMG = 0.0;
    g_sd.novoiceParams.compT = 0.0;
    g_sd.novoiceParams.compR = 0.0;
    g_sd.novoiceParams.compTA = 0.0;
    g_sd.novoiceParams.compTR = 0.0;
    g_sd.novoiceParams = *(snd_dsp_master_no_voice_params *)&master->compE;
    g_sd.novoiceBus->SetEffectParameters(0, &g_sd.novoiceParams, 28u, 0);
}

void __cdecl SD_PauseVoice(int voiceIndex)
{
    g_snd.voice[voiceIndex].paused = 1;
    if (g_snd.voice[voiceIndex].soundFileInfo.loadingState != SFLS_LOADING)
        g_sd.voices[voiceIndex]->Stop(0, 0);
}

void __cdecl SD_UnpauseVoice(int voiceIndex)
{
    if (g_snd.voice[voiceIndex].soundFileInfo.loadingState != SFLS_LOADING)
        g_sd.voices[voiceIndex]->Start(0, 0);
}

__int64 SD_BO1SamplesPlayed(int voiceIndex)
{
    XAUDIO2_VOICE_STATE state;

    if (g_snd.voice[voiceIndex].soundFileInfo.loadingState == SFLS_LOADING || !g_sd.voices[voiceIndex])
        return -1;
    g_sd.voices[voiceIndex]->GetState(&state);
    return (__int64)state.SamplesPlayed;
}

void __cdecl SD_UpdateVoice(unsigned int voiceIndex)
{
    HRESULT hr; // [esp+1Ch] [ebp-18h]
    XAUDIO2_VOICE_STATE state; // [esp+20h] [ebp-14h] BYREF
    snd_voice_t *voice; // [esp+30h] [ebp-4h]

    bcassert(voiceIndex, SND_MAX_VOICES);
    iassert(!SND_IsVoiceFree(voiceIndex));

    if (!SND_IsStream(voiceIndex) || (SD_UpdateStreamVoice(voiceIndex), g_snd.voiceAliasHash[voiceIndex]))
    {
        if (g_snd.voice[voiceIndex].soundFileInfo.loadingState != SFLS_LOADING)
        {
            voice = &g_snd.voice[voiceIndex];
            SDXA2_UpdateVoiceSends(voiceIndex);
            g_sd.voices[voiceIndex]->GetState(&state);
            if (!voice->startDelay && !state.SamplesPlayed)
            {
                if (state.BuffersQueued)
                {
                    if (!voice->paused)
                    {
                        hr = g_sd.voices[voiceIndex]->Start(0, 0);
                        iassert(hr == S_OK);
                    }
                }
            }
            if (state.BuffersQueued)
            {
                g_sd.voices[voiceIndex]->SetFrequencyRatio(SND_GetPitch(voice), 0);
            }
            else
            {
                SND_StopVoice(voiceIndex);
            }
        }
    }
}

void __cdecl SDXA2_UpdateVoiceSends(int voiceIndex)
{
    unsigned int out; // [esp+Ch] [ebp-13Ch]
    unsigned int j; // [esp+14h] [ebp-134h]
    unsigned int channel; // [esp+18h] [ebp-130h]
    HRESULT hr; // [esp+1Ch] [ebp-12Ch]
    unsigned int ii; // [esp+20h] [ebp-128h]
    unsigned int n; // [esp+24h] [ebp-124h]
    unsigned int m; // [esp+28h] [ebp-120h]
    unsigned int k; // [esp+2Ch] [ebp-11Ch]
    unsigned int i; // [esp+30h] [ebp-118h]
    unsigned int outputChannels; // [esp+34h] [ebp-114h]
    snd_voice_t *voice; // [esp+38h] [ebp-110h]
    unsigned int inputChannels; // [esp+3Ch] [ebp-10Ch]
    IXAudio2SourceVoice *xvoice; // [esp+40h] [ebp-108h]
    VoiceInfo *params; // [esp+44h] [ebp-104h]
    float volumes[64]; // [esp+48h] [ebp-100h] BYREF

    iassert(!SND_IsVoiceFree(voiceIndex));

    voice = &g_snd.voice[voiceIndex];
    xvoice = g_sd.voices[voiceIndex];
    params = &g_sd.voiceInfos[voiceIndex];

    params->params.lpfAttenuation = SND_GetLpfLevel(voice);
    params->params.lpfRatio = 0.25f;
    params->params.frameRate = 48000.0f;
    params->params.futz.blend = voice->futzBlend;
    params->params.futz.bpfF = snd_futz_bpf_f->current.value;
    params->params.futz.bpfQ = snd_futz_bpf_q->current.value;
    params->params.futz.lsG = snd_futz_ls_g->current.value;
    params->params.futz.lsF = snd_futz_ls_f->current.value;
    params->params.futz.lsQ = snd_futz_ls_q->current.value;
    params->params.futz.distortion = snd_futz_distortion->current.value;
    params->params.futz.pregain = snd_futz_preg->current.value;
    params->params.futz.postgain = snd_futz_postg->current.value;
    params->params.futz.squelch.tg = snd_futz_tg->current.value;
    params->params.futz.squelch.th = snd_futz_th->current.value;
    params->params.futz.preclip = snd_futz_clip_pre->current.value;
    params->params.futz.postclip = snd_futz_clip_post->current.value;

    xvoice->SetEffectParameters(0, params, 64u, 0);

    inputChannels = voice->pan.input_channel_count;
    outputChannels = voice->pan.output_channel_count;

    for (i = 0; i < 64; ++i)
    {
        volumes[i] = 0.0f;
    }

    switch (outputChannels)
    {
    case 1:
        for (k = 0; k < inputChannels; ++k)
        {
            volumes[k] = Snd_SpeakerMapGetVolume( &voice->pan, k, 0) * 0.5 * voice->wetLevel;
            volumes[inputChannels + k] = Snd_SpeakerMapGetVolume( &voice->pan, k, 0) * 0.5 * voice->wetLevel;
            volumes[2 * inputChannels + k] = Snd_SpeakerMapGetVolume( &voice->pan, k, 0) * 0.5 * voice->wetLevel;
            volumes[3 * inputChannels + k] = Snd_SpeakerMapGetVolume( &voice->pan, k, 0) * 0.5 * voice->wetLevel;
        }
        break;
    case 2:
        for (m = 0; m < inputChannels; ++m)
        {
            volumes[m] = Snd_SpeakerMapGetVolume( &voice->pan, m, 0) * 0.70710677 * voice->wetLevel;
            volumes[inputChannels + m] = Snd_SpeakerMapGetVolume( &voice->pan, m, 1) * 0.70710677 * voice->wetLevel;
            volumes[2 * inputChannels + m] = Snd_SpeakerMapGetVolume( &voice->pan, m, 1) * 0.70710677 * voice->wetLevel;
            volumes[3 * inputChannels + m] = Snd_SpeakerMapGetVolume( &voice->pan, m, 0) * 0.70710677 * voice->wetLevel;
        }
        break;
    case 6:
        for (n = 0; n < inputChannels; ++n)
        {
            volumes[n] = Snd_SpeakerMapGetVolume( &voice->pan, n, 4) * voice->wetLevel;
            volumes[inputChannels + n] = Snd_SpeakerMapGetVolume( &voice->pan, n, 1) * voice->wetLevel;
            volumes[2 * inputChannels + n] = Snd_SpeakerMapGetVolume( &voice->pan, n, 5) * voice->wetLevel;
            volumes[3 * inputChannels + n] = Snd_SpeakerMapGetVolume( &voice->pan, n, 0) * voice->wetLevel;
            volumes[3 * inputChannels + n] = Snd_SpeakerMapGetVolume( &voice->pan, n, 2) * 0.70710677 * voice->wetLevel
                + volumes[3 * inputChannels + n];
            volumes[inputChannels + n] = Snd_SpeakerMapGetVolume( &voice->pan, n, 2) * 0.70710677 * voice->wetLevel
                + volumes[inputChannels + n];
        }
        break;
    case 8:
        for (ii = 0; ii < inputChannels; ++ii)
        {
            volumes[inputChannels + ii] = Snd_SpeakerMapGetVolume( &voice->pan, ii, 1) * voice->wetLevel;
            volumes[3 * inputChannels + ii] = Snd_SpeakerMapGetVolume( &voice->pan, ii, 0) * voice->wetLevel;
            volumes[3 * inputChannels + ii] = Snd_SpeakerMapGetVolume( &voice->pan, ii, 2) * 0.70710677 * voice->wetLevel
                + volumes[3 * inputChannels + ii];
            volumes[inputChannels + ii] = Snd_SpeakerMapGetVolume( &voice->pan, ii, 2) * 0.70710677 * voice->wetLevel
                + volumes[inputChannels + ii];
            volumes[2 * inputChannels + ii] = Snd_SpeakerMapGetVolume( &voice->pan, ii, 5) * 0.70710677 * voice->wetLevel;
            volumes[2 * inputChannels + ii] = Snd_SpeakerMapGetVolume( &voice->pan, ii, 7) * 0.70710677 * voice->wetLevel
                + volumes[2 * inputChannels + ii];
            volumes[ii] = Snd_SpeakerMapGetVolume( &voice->pan, ii, 6) * 0.70710677 * voice->wetLevel;
            volumes[ii] = Snd_SpeakerMapGetVolume( &voice->pan, ii, 4) * 0.70710677 * voice->wetLevel + volumes[ii];
        }
        break;
    }
    hr = g_sd.voices[voiceIndex]->SetOutputMatrix(g_sd.radverbBus, inputChannels, 4u, volumes, 0);
    iassert(hr == S_OK);
    
    for (channel = 0; channel < outputChannels; ++channel)
    {
        for (j = 0; j < inputChannels; ++j)
        {
            out = SDXA2_ChannelFixup(outputChannels, channel);
            volumes[j + channel * inputChannels] = Snd_SpeakerMapGetVolume( &voice->pan, j, out) * voice->dryLevel;
        }
    }
    if ((voice->alias->flags & 0x3000) >> 12 == 2)
    {
        hr = xvoice->SetOutputMatrix(g_sd.masterBus, inputChannels, outputChannels, volumes, 0);
    }
    else
    {
        hr = xvoice->SetOutputMatrix(g_sd.novoiceBus, inputChannels, outputChannels, volumes, 0);
    }

    iassert(hr == S_OK);
}

int __cdecl SD_StartAlias(SndStartAliasInfo *startAliasInfo, unsigned int voice)
{
    bcassert(voice, SND_MAX_VOICES);
    
    if ( SND_IsStream(voice) )
        return SND_StartAliasStream(startAliasInfo, voice);
    else
        return SND_StartAliasRam(startAliasInfo, voice);
}

int __cdecl SND_StartAliasRam(SndStartAliasInfo *startAliasInfo, int voiceIndex)
{
    unsigned int total_msec; // [esp+20h] [ebp-18h]
    unsigned int rate; // [esp+28h] [ebp-10h]
    snd_asset *snd; // [esp+30h] [ebp-8h]
    bool isLooping; // [esp+34h] [ebp-4h]

    iassert(SND_IsVoiceFree(voiceIndex));

    isLooping = (startAliasInfo->alias->flags & 1) != 0;
    snd = &startAliasInfo->alias->soundFile->u.loadSnd->sound;
    if (!iSND_CreateVoice(voiceIndex, snd, isLooping, (startAliasInfo->alias->flags & 0x3000) >> 12))
    {
        return -1;
    }
    rate = snd->frame_rate;

    if ( isLooping )
        total_msec = 0;
    else
        total_msec = startAliasInfo->startDelay + (__int64)((double)snd->frame_count * 1000.0 / (double)rate);

    SND_SetSoundFileVoiceInfo(voiceIndex, snd->channel_count, rate, total_msec, 0, SFLS_LOADED);
    SND_SetVoiceStartInfo(voiceIndex, startAliasInfo);

    iassert(startAliasInfo->playbackId != SND_PLAYBACKID_NOTPLAYED);

    return startAliasInfo->playbackId;
}