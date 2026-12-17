#pragma once
#include "zayglue.hpp"

// Socket.IO client over the platform-independent WebSocket message API.
class GlueNodeClient : public BOSS::ZayGlue
{
public:
    bool Register(BOSS::ZaySon& zayson, const BOSS::ZayGlue::Bindings& bindings) override;
};
