#include "app/host_audio.h"

#include <windows.h>
#include <wrl/client.h>
#include <xaudio2.h>

#include <array>

#include "app/audio_record.h"

namespace spe::app {

namespace {

class XAudio2Audio final : public HostAudio {
public:
    explicit XAudio2Audio(cd::ChdDisc& disc) : feed_(disc) {}

    ~XAudio2Audio() override {
        if (driver_voice_) driver_voice_->DestroyVoice();
        if (master_) master_->DestroyVoice();
        xaudio_.Reset();
        if (com_) CoUninitialize();
    }

    bool init(std::string& error) {
        com_ = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        HRESULT hr = XAudio2Create(&xaudio_, 0, XAUDIO2_DEFAULT_PROCESSOR);
        if (FAILED(hr)) return error = "XAudio2Create failed", false;
        hr = xaudio_->CreateMasteringVoice(&master_);
        if (FAILED(hr)) return error = "no audio output device", false;
        WAVEFORMATEX wf{};
        wf.wFormatTag = WAVE_FORMAT_PCM;
        wf.nChannels = 2;
        wf.nSamplesPerSec = 44100;
        wf.wBitsPerSample = 16;
        wf.nBlockAlign = 4;
        wf.nAvgBytesPerSec = 44100 * 4;
        hr = xaudio_->CreateSourceVoice(&driver_voice_, &wf);
        if (FAILED(hr)) return error = "CreateSourceVoice failed", false;
        driver_voice_->Start(0);
        return true;
    }

    void field(sat::Machine& m) override {
        driver_output(m.sound);
        // The CD-DA the drive plays next, queued into the sound chip's CD-DA inputs: the chip mixes it at the
        // driver's EFSDL/EFPAN of slots 16/17 and its DSP reads it as EXTS0/1 (audio_record.h, CddaFeed).
        feed_.field(m);
        stats_.cd_queued = feed_.queued_sectors();
        stats_.cd_resyncs = feed_.resyncs();
    }

    void hold(bool on) override {
        if (!driver_voice_) return;
        if (on) driver_voice_->Stop(0);
        else driver_voice_->Start(0);
    }

    void set_rate(double ratio) override {
        if (driver_voice_) driver_voice_->SetFrequencyRatio(float(ratio));
    }

    Stats stats() const override { return stats_; }

private:
    // The chip's samples rendered since the last field, as one buffer; dropped while XAudio2 is behind.
    void driver_output(snd::Driver& d) {
        auto& buf = driver_ring_[driver_next_];
        const std::size_t n = d.take(buf.data(), buf.size() / 2);
        if (n == 0) return;
        XAUDIO2_VOICE_STATE vs{};
        driver_voice_->GetState(&vs, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        stats_.driver_queued = vs.BuffersQueued;
        if (vs.BuffersQueued >= kDriverRing - 1) {
            ++stats_.driver_dropped;
            return;
        }
        if (vs.BuffersQueued == 0 && submitted_) ++stats_.driver_empty;
        XAUDIO2_BUFFER xb{};
        xb.AudioBytes = UINT32(n * 4);
        xb.pAudioData = reinterpret_cast<const BYTE*>(buf.data());
        driver_voice_->SubmitSourceBuffer(&xb);
        driver_next_ = (driver_next_ + 1) % kDriverRing;
        submitted_ = true;
        stats_.driver_queued = vs.BuffersQueued + 1;
    }

    CddaFeed feed_;
    bool com_ = false;
    Microsoft::WRL::ComPtr<IXAudio2> xaudio_;
    IXAudio2MasteringVoice* master_ = nullptr;
    static constexpr std::size_t kDriverRing = 8;  // driver buffers XAudio2 may hold (a field each)
    IXAudio2SourceVoice* driver_voice_ = nullptr;
    std::array<std::array<std::int16_t, 2 * 2048>, kDriverRing> driver_ring_{};
    std::size_t driver_next_ = 0;
    bool submitted_ = false;
    Stats stats_;
};

}  // namespace

std::unique_ptr<HostAudio> HostAudio::create(cd::ChdDisc& disc, std::string& error) {
    auto a = std::make_unique<XAudio2Audio>(disc);
    if (!a->init(error)) return nullptr;
    return a;
}

}  // namespace spe::app
