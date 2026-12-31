#include "media/mp3.h"

#include "platform/check.h"
#include "platform/media_foundation.h"

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <stdexcept>

namespace to_me_my_music::media {
namespace {

using Microsoft::WRL::ComPtr;
using platform::check;

constexpr char read_message[] = "Windows could not read the sound from YouTube.";
constexpr char write_message[] = "Could not write the MP3.";
constexpr DWORD sound_stream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);

class Com {
public:
    Com() { check(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "Could not start Windows' media tools."); }
    ~Com() { CoUninitialize(); }
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
};

// Makes the reader decode the sound. Returns the exact format it gives.
ComPtr<IMFMediaType> decode_sound(IMFSourceReader* reader)
{
    ComPtr<IMFMediaType> type;
    check(MFCreateMediaType(&type), read_message);
    check(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio), read_message);
    check(type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM), read_message);
    check(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16), read_message);
    check(reader->SetCurrentMediaType(sound_stream, nullptr, type.Get()), read_message);
    ComPtr<IMFMediaType> decoded;
    check(reader->GetCurrentMediaType(sound_stream, &decoded), read_message);
    return decoded;
}

UINT32 value_of(IMFMediaType* type, const GUID& attribute)
{
    return MFGetAttributeUINT32(type, attribute, 0);
}

bool has_same_layout(IMFMediaType* first, IMFMediaType* second)
{
    return value_of(first, MF_MT_AUDIO_SAMPLES_PER_SECOND) == value_of(second, MF_MT_AUDIO_SAMPLES_PER_SECOND)
        && value_of(first, MF_MT_AUDIO_NUM_CHANNELS) == value_of(second, MF_MT_AUDIO_NUM_CHANNELS);
}

// The highest quality Windows can make for this sound.
ComPtr<IMFMediaType> best_mp3_type(IMFMediaType* decoded)
{
    ComPtr<IMFCollection> types;
    check(MFTranscodeGetAudioOutputAvailableTypes(MFAudioFormat_MP3, MFT_ENUM_FLAG_ALL, nullptr, &types),
          "Windows' MP3 encoder is not available.");
    DWORD count = 0;
    check(types->GetElementCount(&count), write_message);
    ComPtr<IMFMediaType> best;
    for (DWORD index = 0; index < count; ++index) {
        ComPtr<IUnknown> element;
        ComPtr<IMFMediaType> type;
        const bool matches = SUCCEEDED(types->GetElement(index, &element)) && SUCCEEDED(element.As(&type))
            && has_same_layout(type.Get(), decoded);
        if (matches && (!best || value_of(type.Get(), MF_MT_AUDIO_AVG_BYTES_PER_SECOND)
                            > value_of(best.Get(), MF_MT_AUDIO_AVG_BYTES_PER_SECOND))) {
            best = type;
        }
    }
    if (!best) {
        throw std::runtime_error("Windows has no MP3 format for this sound.");
    }
    return best;
}

// Null at the end.
ComPtr<IMFSample> read_sample(IMFSourceReader* reader)
{
    ComPtr<IMFSample> sample;
    DWORD flags = 0;
    while (!sample && !(flags & MF_SOURCE_READERF_ENDOFSTREAM)) {
        check(reader->ReadSample(sound_stream, 0, nullptr, &flags, nullptr, &sample), read_message);
        check(flags & MF_SOURCE_READERF_ERROR ? E_FAIL : S_OK, read_message);
    }
    return sample;
}

void convert(const std::filesystem::path& sound, const std::filesystem::path& mp3)
{
    ComPtr<IMFSourceReader> reader;
    check(MFCreateSourceReaderFromURL(sound.c_str(), nullptr, &reader), read_message);
    const ComPtr<IMFMediaType> decoded = decode_sound(reader.Get());

    ComPtr<IMFSinkWriter> writer;
    DWORD stream = 0;
    check(MFCreateSinkWriterFromURL(mp3.c_str(), nullptr, nullptr, &writer), write_message);
    check(writer->AddStream(best_mp3_type(decoded.Get()).Get(), &stream), write_message);
    check(writer->SetInputMediaType(stream, decoded.Get(), nullptr), write_message);
    check(writer->BeginWriting(), write_message);
    while (const ComPtr<IMFSample> sample = read_sample(reader.Get())) {
        check(writer->WriteSample(stream, sample.Get()), write_message);
    }
    check(writer->Finalize(), write_message);
}

} // namespace

void write_mp3(const std::filesystem::path& sound, const std::filesystem::path& mp3)
{
    const Com com;
    const platform::MediaFoundation media_foundation;
    convert(sound, mp3);
}

} // namespace to_me_my_music::media
