#pragma once
#include "zayglue.hpp"
#include <service/boss_zaywidget.hpp>

class GlueLocal final : public BOSS::ZayGlue {
public:
    bool Register(BOSS::ZaySon&, const BOSS::ZayGlue::Bindings&) override;
};
