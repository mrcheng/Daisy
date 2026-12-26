#include "daisy_seed.h"
#include "kicki_render.h"

using namespace daisy;
DaisySeed hw;
AnalogControl master_dist_knob;

constexpr float kBaseFreqHz       = 40.0f;
constexpr float kPitchAmountHz    = 186.0f;
constexpr float kPitchDecaySec    = 0.045f;
constexpr float kAttackSec        = 0.007f;
constexpr float kAmpDecaySec      = 0.070f;
constexpr float kSustainLevel     = 0.75f;
constexpr float kReleaseSec       = 0.120f;
constexpr float kLowpassCutoffHz  = 790.0f;
constexpr float kResonance        = 0.78f;
constexpr bool  kSimpleClipOn     = true;
constexpr float kSimpleClipDrive  = 0.02f;
constexpr bool  kOverdriveOn      = true;
constexpr float kOverdriveDrive   = 0.01f;
constexpr bool  kWavefolderOn     = true;
constexpr float kWavefolderDrive  = 0.04f;
constexpr bool  kSaturationOn     = true;
constexpr bool  kSaturationPost   = true;
constexpr float kSaturationDrive  = 0.07f;
constexpr bool  kTwisterOn        = true;
constexpr bool  kTwisterPost      = true;
constexpr float kTwisterMaster    = 1.00f;
constexpr float kTwisterRatio     = 4.0f;
constexpr float kTwisterAttackSec = 0.006f;
constexpr float kTwisterPull      = 0.35f;
constexpr float kTwisterRecoverySec = 0.220f;
constexpr float kTwisterAccent    = 0.30f;
constexpr float kTwisterStruggle  = 0.32f;
constexpr float kOutputGain       = 0.70f;

// Reserved for a future 10k pot: 3V3 -> pot -> GND, wiper to Daisy Seed A0/D15.
constexpr bool  kMasterDistKnobEnabled = false;
constexpr Pin   kMasterDistKnobPin     = seed::A0;
constexpr float kMasterDistMin         = 0.00f;
constexpr float kMasterDistMax         = 2.00f;

static float MasterDistMultiplier()
{
    if(!kMasterDistKnobEnabled)
        return 1.0f;

    float knob = master_dist_knob.Process();
    return kMasterDistMin + knob * (kMasterDistMax - kMasterDistMin);
}

static void InitMasterDistKnob(float control_rate)
{
    if(!kMasterDistKnobEnabled)
        return;

    AdcChannelConfig adc_cfg[1];
    adc_cfg[0].InitSingle(kMasterDistKnobPin);
    hw.adc.Init(adc_cfg, 1);
    master_dist_knob.Init(hw.adc.GetPtr(0), control_rate);
    hw.adc.Start();
}

static void AudioCallback(AudioHandle::InputBuffer, AudioHandle::OutputBuffer out, size_t size)
{
    RenderKick(out[0], out[1], size, MasterDistMultiplier(), kTwisterMaster);
}

int main()
{
    hw.Configure();
    hw.Init();
    hw.SetAudioBlockSize(4);
    InitMasterDistKnob(hw.AudioCallbackRate());
    InitKick(hw.AudioSampleRate());
    // Default Seed voice stays editable with tools/apply_firmware_values.py.
    const Settings seed_sound = {
        kBaseFreqHz, kPitchAmountHz, kPitchDecaySec, kAttackSec, kAmpDecaySec,
        kSustainLevel, kReleaseSec, kLowpassCutoffHz, kResonance, 1, kTwisterMaster,
        kSimpleClipOn, kSimpleClipDrive, kOverdriveOn, kOverdriveDrive,
        kWavefolderOn, kWavefolderDrive, kSaturationOn, kSaturationPost,
        kSaturationDrive, kTwisterPost, kTwisterOn, kTwisterRatio, kTwisterAttackSec,
        kTwisterPull, kTwisterRecoverySec, kTwisterAccent, kTwisterStruggle, kOutputGain, 80};
    TriggerKick(seed_sound);
    hw.StartAudio(AudioCallback);
    while(1) {}
}
