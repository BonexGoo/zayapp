#pragma once
#include "zayglue.hpp"
#include <service/boss_zaywidget.hpp>

// Generic UV-data animation and pointer input; no application identifiers.
class GlueUvApng : public BOSS::ZayGlue {
public:
    bool Register(BOSS::ZaySon& zayson,const BOSS::ZayGlue::Bindings& bindings) override;
};
