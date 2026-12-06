#pragma once
#include "zayglue.hpp"
#include <service/boss_zaywidget.hpp>

// Generic, independently registered module; no application-specific data or callbacks.
class GlueFileMedia : public BOSS::ZayGlue {
public:
    bool Register(BOSS::ZaySon& zayson, const BOSS::ZayGlue::Bindings& bindings) override;
};
