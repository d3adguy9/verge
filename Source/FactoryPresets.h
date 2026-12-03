#pragma once
#include <array>

namespace verge {
enum class PresetCategory {Init,Drums,Bass,Melody,Position};
struct WidthSettings {float amount,punch,lowGuard,mix;};
struct BandSettings {
    std::array<float,3> cuts;
    std::array<float,4> widths;
    int count=2;
};
struct PositionSettings {float x=0,y=0;bool enabled=false;};
struct FactoryPreset {
    const char* name;
    PresetCategory category;
    WidthSettings width;
    BandSettings bands;
    PositionSettings position{};
};
constexpr BandSettings two(float cut,float low,float high){
    return {{cut,240,4000},{low,high,100,100},2};
}
constexpr BandSettings three(float cut1,float cut2,float low,float mid,float high){
    return {{cut1,cut2,4000},{low,mid,high,100},3};
}
constexpr BandSettings four(float cut1,float cut2,float cut3,float low,float lm,float um,float high){
    return {{cut1,cut2,cut3},{low,lm,um,high},4};
}
inline constexpr std::array<FactoryPreset,21> factoryPresets{{
    {"Init",PresetCategory::Init,{100,0,120,100},two(1000,100,100)},

    {"Kick Lock",PresetCategory::Drums,{100,90,35,92},three(175,4200,37,96,132)},
    {"Hat Sparks",PresetCategory::Drums,{100,18,145,85},three(2100,7600,98,105,182)},
    {"Snap & Spread",PresetCategory::Drums,{105,100,118,100},two(290,93,155)},
    {"Room Shoulders",PresetCategory::Drums,{100,70,90,76},four(210,690,2900,83,168,122,98)},
    {"Tight Break",PresetCategory::Drums,{91,30,82,94},three(340,5200,69,76,108)},

    {"Iron Sub",PresetCategory::Bass,{100,18,0,100},two(122,0,92)},
    {"808 Halo",PresetCategory::Bass,{100,54,190,67},three(190,1300,100,113,169)},
    {"Split Growl",PresetCategory::Bass,{100,35,75,90},four(105,340,1750,40,78,176,112)},
    {"Upper Teeth",PresetCategory::Bass,{100,16,85,80},three(440,3200,95,160,63)},
    {"Narrow Bass",PresetCategory::Bass,{68,5,20,85},two(560,70,95)},

    {"Hook Bloom",PresetCategory::Melody,{118,12,125,86},two(900,97,135)},
    {"Glass Canopy",PresetCategory::Melody,{100,15,170,80},three(700,4700,91,100,183)},
    {"Warm Shoulders",PresetCategory::Melody,{100,25,100,95},three(260,2400,95,160,78)},
    {"Double Halo",PresetCategory::Melody,{100,40,145,90},four(200,850,3600,75,153,67,171)},
    {"Tucked Sample",PresetCategory::Melody,{89,25,100,94},two(3100,68,124)},

    {"Behind You",PresetCategory::Position,{100,0,120,100},two(1000,100,100),{0,-100,true}},
    {"Left Wing",PresetCategory::Position,{92,75,115,87},two(240,88,108),{-100,0,true}},
    {"Front Right",PresetCategory::Position,{100,46,130,95},two(2100,96,112),{70,70,true}},
    {"Ghost Corner",PresetCategory::Position,{100,15,180,90},three(450,3600,94,105,149),{-53,-84,true}},
    {"Up Front",PresetCategory::Position,{81,30,100,72},two(2600,100,91),{0,93,true}},
}};

inline constexpr std::array<PresetCategory,4> factoryCategories{
    PresetCategory::Drums,PresetCategory::Bass,PresetCategory::Melody,PresetCategory::Position
};
inline const char* presetCategoryName(PresetCategory category){
    switch(category){
        case PresetCategory::Drums:return "Drums";
        case PresetCategory::Bass:return "Bass & 808";
        case PresetCategory::Melody:return "Melody & Loops";
        case PresetCategory::Position:return "Binaural";
        case PresetCategory::Init:return "Init";
    }
    return "";
}
}
