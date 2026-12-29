#pragma once
#include <windows.h>
#include <cstdio>
#include <cmath>
#include <string>
#include <sstream>
#include "kicki_file.h"

struct SoundMemory
{
    float pitch, decay, dist, twist;
    int bpm;

    static SoundMemory From(const Settings& s)
    {
        return {0, 0, s.masterDist, s.masterTwister, int(s.bpm)};
    }

    bool Valid() const
    {
        return std::abs(pitch) <= 1 && std::abs(decay) <= 1
               && dist >= 0 && dist <= 2 && twist >= 0 && twist <= 2
               && bpm >= 30 && bpm <= 300;
    }
};

struct Memory
{
    SoundMemory slots[6];
    kicki_file::Drum drums[6];
    unsigned active = 0;
    std::wstring path;

    void Reset(unsigned i)
    {
        drums[i] = {bank[i].sound, {}};
        slots[i] = SoundMemory::From(drums[i].sound);
    }

    void Import(unsigned i, const kicki_file::Drum& drum)
    {
        drums[i] = drum;
        slots[i] = SoundMemory::From(drum.sound);
    }

    void Load()
    {
        for(unsigned i=0; i<6; ++i) Reset(i);
        LoadLocal();
    }

    void LoadLocal()
    {
        wchar_t base[MAX_PATH];
        DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH);
        if(length && length < MAX_PATH)
        {
            std::wstring dir = std::wstring(base) + L"\\Kicki";
            if(CreateDirectoryW(dir.c_str(),nullptr) || GetLastError()==ERROR_ALREADY_EXISTS)
            {
                path = dir + L"\\presets-v1.txt";
                std::ifstream file{std::filesystem::path(path)};
                if(file) return Read(file);
            }
        }
        // A shared build seeds new profiles only. Local edits take priority.
        if(HRSRC resource = FindResourceW(nullptr,MAKEINTRESOURCEW(301),MAKEINTRESOURCEW(10)))
        {
            if(auto bytes = LockResource(LoadResource(nullptr,resource)))
            {
                std::istringstream snapshot(std::string(static_cast<const char*>(bytes),
                                                        SizeofResource(nullptr,resource)));
                Read(snapshot);
            }
        }
    }

    void Read(std::istream& file)
    {
        unsigned selected;
        if(file >> selected && selected<6) active=selected;
        for(auto& slot : slots)
        {
            SoundMemory s;
            if(!(file >> s.pitch >> s.decay >> s.dist >> s.twist >> s.bpm)) break;
            if(s.Valid()) slot=s;
        }
        // Existing v1 files end here. Each optional line holds one imported sound.
        std::string line;
        std::getline(file,line);
        for(auto& drum : drums)
        {
            if(!std::getline(file,line)) break;
            if(!line.empty() && line.back()=='\r') line.pop_back();
            if(line.empty()) continue;
            try {
                drum = kicki_file::Decode(kicki_file::JsonObject::Parse(winrt::to_hstring(line)));
            } catch(const winrt::hresult_error&) {
                // Keep the factory sound if this slot is unreadable.
            }
        }
    }

    bool Save() const
    {
        if(path.empty()) return false;
        const auto temp = path + L".tmp";
        FILE* file = _wfopen(temp.c_str(),L"wt");
        if(!file) return false;
        fprintf(file,"%u\n",active);
        for(const auto& s : slots)
            fprintf(file,"%.9g %.9g %.9g %.9g %d\n",s.pitch,s.decay,s.dist,s.twist,s.bpm);
        for(const auto& drum : drums)
            fprintf(file,"%s\n",drum.json.c_str());
        bool ok = !ferror(file);
        if(fclose(file) || !ok) return false;
        return MoveFileExW(temp.c_str(),path.c_str(),
                           MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    }
};
