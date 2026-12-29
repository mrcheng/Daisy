#pragma once
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <filesystem>
#include <fstream>
#include <cmath>
#include "kicki_render.h"

namespace kicki_file
{
using winrt::Windows::Data::Json::JsonObject;

struct Drum
{
    Settings sound{};
    std::string json;
};

inline Drum Decode(const JsonObject& obj)
{
    auto number = [&](const wchar_t* key, double lo, double hi) {
        const double n = obj.GetNamedNumber(key);
        if(!std::isfinite(n) || n < lo || n > hi) throw winrt::hresult_invalid_argument();
        return static_cast<float>(n);
    };
    auto unit = [&](const wchar_t* key) { return number(key,0,1); };
    Settings s{};
    s.baseFreq = number(L"baseFreq",32,90);
    s.pitchAmount = number(L"pitchAmount",0,220);
    s.pitchDecay = number(L"pitchDecay",.01,.25);
    s.attack = number(L"attack",.001,.2);
    s.ampDecay = number(L"ampDecay",.02,1.2);
    s.sustain = unit(L"sustain");
    s.release = number(L"release",.005,.5);
    s.cutoff = number(L"cutoff",80,3000);
    s.resonance = unit(L"resonance");
    s.masterDist = number(L"masterDist",0,2);
    s.masterTwister = number(L"masterTwister",0,2);
    s.simpleClipOn = obj.GetNamedBoolean(L"simpleClipOn");
    s.simpleClipDrive = unit(L"simpleClipDrive");
    s.overdriveOn = obj.GetNamedBoolean(L"overdriveOn");
    s.overdriveDrive = unit(L"overdriveDrive");
    s.wavefolderOn = obj.GetNamedBoolean(L"wavefolderOn");
    s.wavefolderDrive = unit(L"wavefolderDrive");
    s.saturationOn = obj.GetNamedBoolean(L"saturationOn");
    s.saturationPost = obj.GetNamedBoolean(L"saturationPost");
    s.saturationDrive = unit(L"saturationDrive");
    s.twisterPost = obj.GetNamedBoolean(L"twisterPost");
    s.twisterOn = obj.GetNamedBoolean(L"twisterOn");
    s.twisterRatio = number(L"twisterRatio",1,12);
    s.twisterAttack = number(L"twisterAttack",.001,.08);
    s.twisterPull = unit(L"twisterPull");
    s.twisterRecovery = number(L"twisterRecovery",.03,.8);
    s.twisterAccent = unit(L"twisterAccent");
    s.twisterStruggle = unit(L"twisterStruggle");
    s.gain = unit(L"gain");
    s.bpm = number(L"bpm",30,300);
    return {s,winrt::to_string(obj.Stringify())};
}

inline Drum Load(const wchar_t* path)
{
    std::ifstream file(std::filesystem::path(path),std::ios::binary | std::ios::ate);
    const auto size = file.tellg();
    if(size <= 0 || size > 1024*1024) throw winrt::hresult_invalid_argument();
    std::string text(static_cast<size_t>(size),0);
    if(!file.seekg(0).read(text.data(),size)) throw winrt::hresult_invalid_argument();
    if(text.compare(0,3,"\xef\xbb\xbf")==0) text.erase(0,3);
    const auto root = JsonObject::Parse(winrt::to_hstring(text));
    const auto format = root.GetNamedString(L"format");
    const double version = root.GetNamedNumber(L"version");
    if(format != L"kicki-drum" || version != 1) throw winrt::hresult_invalid_argument();
    return Decode(root.GetNamedObject(L"settings"));
}
}
