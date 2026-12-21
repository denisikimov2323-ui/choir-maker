// Заводские пресеты: значения поверх параметров по умолчанию.
#pragma once
#include <utility>
#include <vector>

struct FactoryPreset {
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

// mode: 0 унисон, 1 гармония, 2 микс. profile: порядок из Profiles.h.
inline const std::vector<FactoryPreset>& factoryPresets() {
    static const std::vector<FactoryPreset> list = {
        { "SMALL CHOIR", { {"mode",0}, {"profile",9}, {"unison",6},  {"detune",10}, {"width",0.8f}, {"reverb",14}, {"room",22} } },
        { "GROUP",       { {"mode",0}, {"profile",9}, {"unison",12}, {"detune",13}, {"timing",50},  {"reverb",10}, {"room",35} } },
        { "BIG CHOIR",   { {"mode",2}, {"profile",2}, {"unison",32}, {"harmony",16}, {"width",1.2f}, {"reverb",30}, {"room",50} } },
        { "STADIUM",     { {"mode",0}, {"profile",9}, {"unison",70}, {"timing",85}, {"detune",22}, {"depth",80}, {"reverb",42}, {"room",90}, {"delay",18} } },
        { "MASSIVE",     { {"mode",2}, {"profile",8}, {"unison",60}, {"harmony",40}, {"detune",20}, {"width",1.5f}, {"reverb",36}, {"room",65} } },
        { "UNISON",      { {"mode",0}, {"profile",9}, {"unison",16}, {"detune",9}, {"timing",25}, {"reverb",8} } },
        { "WIDE CHOIR",  { {"mode",0}, {"profile",2}, {"unison",28}, {"width",1.8f}, {"spread",100}, {"detune",18}, {"reverb",22} } },
        { "DARK CHOIR",  { {"mode",2}, {"profile",6}, {"unison",24}, {"harmony",24}, {"scale",1}, {"reverb",34}, {"room",70}, {"depth",65} } },
        { "ANGELIC",     { {"mode",2}, {"profile",7}, {"unison",30}, {"harmony",20}, {"width",1.5f}, {"reverb",45}, {"room",60}, {"delay",10} } },
        { "EPIC CHOIR",  { {"mode",2}, {"profile",8}, {"unison",50}, {"harmony",50}, {"width",1.4f}, {"reverb",38}, {"room",75} } },
        { "MALE CHOIR",  { {"mode",0}, {"profile",0}, {"unison",24}, {"reverb",20} } },
        { "FEMALE CHOIR",{ {"mode",0}, {"profile",1}, {"unison",24}, {"reverb",22} } },
        { "MIXED CHOIR", { {"mode",2}, {"profile",2}, {"unison",24}, {"harmony",24}, {"reverb",26}, {"room",45} } },
        { "HUMAN CHOIR", { {"mode",0}, {"profile",9}, {"unison",20}, {"humanize",70}, {"timing",45}, {"character",65}, {"detune",15}, {"reverb",18} } },
    };
    return list;
}
