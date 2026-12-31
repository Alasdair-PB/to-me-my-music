#include "playback/playback.h"

#include "platform/check.h"
#include "platform/media_foundation.h"

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfmediaengine.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <cmath>

namespace to_me_my_music::playback {
namespace {

using namespace Microsoft::WRL;
using platform::check;

constexpr char open_message[] = "Windows could not play this file.";

// Windows requires something to send events to. The state is read when it is shown instead.
class IgnoreEvents : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IMFMediaEngineNotify> {
public:
    STDMETHODIMP EventNotify(DWORD, DWORD_PTR, DWORD) override { return S_OK; }
};

ComPtr<IMFMediaEngineEx> create_engine()
{
    ComPtr<IMFMediaEngineClassFactory> factory;
    ComPtr<IMFAttributes> settings;
    ComPtr<IMFMediaEngine> engine;
    ComPtr<IMFMediaEngineEx> extended;
    check(CoCreateInstance(CLSID_MFMediaEngineClassFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)),
          open_message);
    check(MFCreateAttributes(&settings, 1), open_message);
    check(settings->SetUnknown(MF_MEDIA_ENGINE_CALLBACK, Make<IgnoreEvents>().Get()), open_message);
    check(factory->CreateInstance(MF_MEDIA_ENGINE_AUDIOONLY, settings.Get(), &engine), open_message);
    check(engine.As(&extended), open_message);
    return extended;
}

} // namespace

struct Playback::Engine {
    platform::MediaFoundation media_foundation; // First, so that it ends last
    ComPtr<IMFMediaEngineEx> player;
    ComPtr<IMFByteStream> stream;
    std::filesystem::path file;
};

Playback::Playback()
    : engine_(std::make_unique<Engine>())
{
}

Playback::~Playback()
{
    close();
}

void Playback::open(const std::filesystem::path& file)
{
    close();
    ComPtr<IMFByteStream> stream;
    check(MFCreateFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE, file.c_str(), &stream),
          open_message);
    engine_->stream = stream;
    engine_->player = create_engine();
    // The address only tells Windows the type. Real names can contain characters that addresses can't.
    const BSTR address = SysAllocString((L"song" + file.extension().wstring()).c_str());
    const HRESULT result = engine_->player->SetSourceFromByteStream(stream.Get(), address);
    SysFreeString(address);
    check(result, open_message);
    check(engine_->player->Play(), open_message);
    engine_->file = file;
}

void Playback::close()
{
    if (engine_->player) {
        engine_->player->Shutdown();
    }
    if (engine_->stream) {
        engine_->stream->Close();
    }
    engine_->player.Reset();
    engine_->stream.Reset();
    engine_->file.clear();
}

void Playback::play()
{
    if (engine_->player) {
        check(engine_->player->Play(), open_message);
    }
}

void Playback::pause()
{
    if (engine_->player) {
        engine_->player->Pause();
    }
}

void Playback::move_to(double seconds)
{
    if (engine_->player) {
        engine_->player->SetCurrentTime(seconds);
    }
}

const std::filesystem::path& Playback::file() const
{
    return engine_->file;
}

State Playback::state() const
{
    if (!engine_->player) {
        return State::empty;
    }
    ComPtr<IMFMediaError> error;
    if (SUCCEEDED(engine_->player->GetError(&error)) && error) {
        return State::failed;
    }
    if (engine_->player->IsEnded()) {
        return State::ended;
    }
    return engine_->player->IsPaused() ? State::paused : State::playing;
}

double Playback::position() const
{
    return engine_->player ? engine_->player->GetCurrentTime() : 0;
}

double Playback::duration() const
{
    const double seconds = engine_->player ? engine_->player->GetDuration() : 0;
    return std::isfinite(seconds) ? seconds : 0;
}

} // namespace to_me_my_music::playback
