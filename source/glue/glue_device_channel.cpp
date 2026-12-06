#include <boss.hpp>
#include "glue_device_channel.hpp"
#include <service/boss_zaywidget.hpp>
#include <platform/boss_platform.hpp>
#include <string>
#include <algorithm>
#include <format/boss_bmp.hpp>
#include <format/boss_png.hpp>
#include "glue_serial_print_cp949.hpp"

ZAY_DECLARE_GLUE_CLASS("device_channel", GlueDeviceChannel)


namespace
{
    #if BOSS_WASM
    // BEGIN BROWSER_SERIAL_PRINT_STATE
    // Browser Web Serial belongs to the main JS context. Keep its handle on the
    // UI thread and yield between write/drain/close phases instead of running the
    // native Tasking worker in a pthread. The public Serial API cannot confirm
    // physical output, so a write attempt still ends with status -2 (uncertain).
    class BrowserSerialPrintJob
    {
    public:
        enum Phase { Idle, Queued, Opening, Draining, Cooling };

        bool Busy() const { return mPending || mTicking; }

        void Start(const String& owner, const String& view, const ZayGlue::Host& host,
            const String& port, sint32 baud, const std::string& wire)
        {
            mOwner = owner;
            mView = view;
            mHost = host;
            mPort = port;
            mBaud = baud;
            mWire = wire;
            mSent = false;
            mPending = true;
            mPhase = (Platform::Utility::CurrentTimeMsec() < mCoolUntil)? Cooling : Queued;
        }

        // Called only by a main-thread procedure. Returns false when no handle,
        // pending job or close-settle timer needs that procedure any longer.
        bool Tick(sint32& status)
        {
            if(mTicking) return true;
            struct Guard { bool& flag; Guard(bool& f) : flag(f) { flag = true; }
                ~Guard() { flag = false; } } GuardInstance(mTicking);
            const uint64 Now = Platform::Utility::CurrentTimeMsec();

            if(mPhase == Draining)
            {
                // An owner disappearing cannot recall bytes already submitted.
                // Keep draining until the deadline, unless the device is lost.
                if(mSerial && Platform::Serial::Connected(mSerial) && Now < mDeadline)
                    return true;
                status = -2;
                mPending = false;
                mWire.clear();
                if(mSerial && Current(mHost, mView, mOwner) && Platform::Serial::Connected(mSerial))
                {
                    // Kitchen slip and receipt may share one port. Reuse the
                    // open handle so asynchronous Close cannot race their Open.
                    mPhase = Idle;
                    mIdleUntil = Now + 5000;
                }
                else CloseHandle();
                Platform::UpdateAllViews();
                return true;
            }

            if(!mPending)
            {
                if(mSerial && (!Current(mCachedHost, mCachedView, mCachedOwner) ||
                    !Platform::Serial::Connected(mSerial) || Now >= mIdleUntil))
                    CloseHandle();
                if(mPhase == Cooling && mCoolUntil <= Now) mPhase = Idle;
                return mSerial || mPhase != Idle;
            }

            if(!Current(mHost, mView, mOwner)) return Fail(status);
            if(Now < mCoolUntil) { mPhase = Cooling; return true; }

            if(mSerial && (mCachedPort != mPort || mCachedBaud != mBaud ||
                mCachedOwner != mOwner || !Platform::Serial::Connected(mSerial)))
            {
                CloseHandle();
                return true;
            }

            if(!mSerial)
            {
                mPhase = Opening;
                // The existing WASM Serial::Open yields while its browser open
                // resolves. mTicking prevents nested procedure re-entry then.
                const uint64 OpenStarted = Platform::Utility::CurrentTimeMsec();
                mSerial = Platform::Serial::Open(mPort, mBaud);
                mCachedPort = mPort;
                mCachedBaud = mBaud;
                mCachedOwner = mOwner;
                mCachedView = mView;
                mCachedHost = mHost;
                if(!mSerial || !Platform::Serial::Connected(mSerial) ||
                    !Current(mHost, mView, mOwner) ||
                    Platform::Utility::CurrentTimeMsec() - OpenStarted > 5000)
                    return Fail(status);
            }

            if(!Platform::Serial::WriteData(mSerial, (bytes) mWire.data(), (sint32) mWire.size()))
                return Fail(status);
            mDeadline = Platform::Utility::CurrentTimeMsec() + 1000 +
                (uint64) ((mWire.size() * 10000ULL + mBaud - 1) / mBaud);
            mSent = true;
            mPhase = Draining;
            Platform::Serial::WriteFlush(mSerial);
            mWire.clear();
            return true;
        }

    private:
        static bool Current(const ZayGlue::Host& host, const String& view, const String& owner)
        {
            const chars Url = Asset::GetWebFilesUrl();
            return host.IsAlive() && owner == view + '|' + String(Url? Url : "");
        }

        void CloseHandle()
        {
            const id_serial Serial = mSerial;
            mSerial = nullptr;
            mCachedPort.Empty();
            mCachedBaud = 0;
            mCachedOwner.Empty();
            mCachedView.Empty();
            // Boss2D detaches C++ immediately, then closes Web Serial streams
            // asynchronously (including a one-second close wait). Allow two
            // seconds before another open; any open failure stays not-sent.
            mCoolUntil = Platform::Utility::CurrentTimeMsec() + 2000;
            mPhase = Cooling;
            if(Serial) Platform::Serial::Close(Serial);
        }

        bool Fail(sint32& status)
        {
            status = mSent? -2 : -1;
            mPending = false;
            mWire.clear();
            if(mSerial) CloseHandle();
            else mPhase = (Platform::Utility::CurrentTimeMsec() < mCoolUntil)? Cooling : Idle;
            Platform::UpdateAllViews();
            return mSerial || mPhase != Idle;
        }

        Phase mPhase = Idle;
        bool mPending = false;
        bool mSent = false;
        bool mTicking = false;
        id_serial mSerial = nullptr;
        String mOwner, mView, mPort;
        ZayGlue::Host mHost;
        sint32 mBaud = 0;
        std::string mWire;
        String mCachedOwner, mCachedView, mCachedPort;
        ZayGlue::Host mCachedHost;
        sint32 mCachedBaud = 0;
        uint64 mDeadline = 0;
        uint64 mIdleUntil = 0;
        uint64 mCoolUntil = 0;
    };
    // END BROWSER_SERIAL_PRINT_STATE
    #endif

    // Generic COM ESC/POS output. UI owns the document, not the device layer.
    // One process-wide job serializes the two roles even if their port is identical.
    struct SerialPrintState
    {
        id_tasking task = nullptr;
        sint32 ticket = 0;
        sint32 status = -4;
        String owner;
        #if BOSS_WASM
            BrowserSerialPrintJob browser;
            sint32 browser_procedure = -1;
        #endif
    };

    SerialPrintState& PrintState()
    {
        static SerialPrintState State;
        return State;
    }

    String PrintOwner(const String& viewname)
    {
        const chars Url = Asset::GetWebFilesUrl();
        return viewname + '|' + String(Url? Url : "");
    }

    #if BOSS_WASM
    void PollBrowserSerialPrint(payload data)
    {
        (void) data;
        auto& S = PrintState();
        if(S.browser.Tick(S.status)) return;
        const sint32 Procedure = S.browser_procedure;
        S.browser_procedure = -1;
        if(Procedure != -1) Platform::SubProcedure(Procedure);
    }
    #endif

    bool LocalPrintSite()
    {
        const chars Site = Asset::GetWebFilesUrl();
        if(!Site) return false;
        const std::string Url(Site);
        size_t Begin = 0;
        if(Url.compare(0, 7, "http://") == 0) Begin = 7;
        else if(Url.compare(0, 8, "https://") == 0) Begin = 8;
        else return false;
        if(Url.find_first_of("\\\r\n\t ") != std::string::npos) return false;
        const std::string Authority = Url.substr(Begin, Url.find_first_of("/?#", Begin) - Begin);
        const size_t Colon = Authority.find(':');
        const std::string Name = Authority.substr(0, Colon);
        if(Name != "localhost" && Name != "127.0.0.1") return false;
        if(Colon != std::string::npos)
        {
            const std::string Port = Authority.substr(Colon + 1);
            if(Port.empty() || Port.size() > 5) return false;
            sint32 N = 0;
            for(char C : Port)
            {
                if(C < '0' || '9' < C) return false;
                N = N * 10 + C - '0';
            }
            if(N < 1 || 65535 < N) return false;
        }
        return true;
    }

    bool PrintPortExists(const String& port)
    {
        if(port.Length() == 0 || port == "OFF" || port.Find(0, "|") != -1) return false;
        const Strings Ports = Platform::Serial::GetAllNames();
        for(sint32 i = 0; i < Ports.Count(); ++i)
            if(Ports[i] == port) return true;
        return false;
    }

    bool ValidPrintBaud(sint32 baud)
    {
        return baud == 1200 || baud == 2400 || baud == 4800 || baud == 9600 || baud == 19200 ||
            baud == 38400 || baud == 57600 || baud == 115200 || baud == 230400;
    }

    // Strict UTF-8 decoding, strip user-supplied printer control characters.
    // Unsupported characters are replaced with '?', as in a legacy text printer.
    uint32 NextPrintChar(const std::string& text, size_t& pos)
    {
        const unsigned char First = (unsigned char) text[pos++];
        if(First < 0x80) return First;
        uint32 Code = 0, Min = 0;
        sint32 More = 0;
        if(0xC2 <= First && First <= 0xDF) {Code = First & 31; More = 1; Min = 0x80;}
        else if(0xE0 <= First && First <= 0xEF) {Code = First & 15; More = 2; Min = 0x800;}
        else if(0xF0 <= First && First <= 0xF4) {Code = First & 7; More = 3; Min = 0x10000;}
        else return '?';
        if(text.size() - pos < (size_t) More) {pos = text.size(); return '?';}
        for(sint32 i = 0; i < More; ++i)
        {
            const unsigned char C = (unsigned char) text[pos];
            if((C & 0xC0) != 0x80) return '?';
            ++pos;
            Code = (Code << 6) | (C & 63);
        }
        if(Code < Min || 0x10FFFF < Code || (0xD800 <= Code && Code <= 0xDFFF)) return '?';
        return Code;
    }

    void AppendPrintLine(std::string& packet, const String& line, sint32 columns)
    {
        if(line.Length() == 0) return;
        const std::string Text((chars) line, line.Length());
        sint32 Col = 0;
        for(size_t Pos = 0; Pos < Text.size();)
        {
            uint32 C = NextPrintChar(Text, Pos);
            if(C < 32 || C == 127) C = ' ';
            const uint16 Enc = (C < 128)? (uint16) C : SerialPrintEncoding::Code(C);
            const sint32 Width = (255 < Enc)? 2 : 1;
            if(columns < Col + Width) {packet += '\n'; Col = 0;}
            if(Width == 2) packet += (char) (Enc >> 8);
            packet += (char) (Enc? (Enc & 255) : '?');
            Col += Width;
        }
        packet += '\n';
    }


    // K1 PrintService.ConvertIMGF: ESC * 33, 24-dot vertical bands.
    // A logo is optional and never changes the caller's text or payment state.
    uint32 PrintBE32(const unsigned char* p)
    {
        return ((uint32) p[0] << 24) | ((uint32) p[1] << 16) | ((uint32) p[2] << 8) | p[3];
    }

    bool AppendPrintLogo(std::string& packet, const String& path)
    {
        if(path.Length() == 0 || path == "OFF") return true;
        const std::string Name((chars) path, path.Length());
        if(Name.size() < 11 || Name.size() > 180 || Name.compare(0, 6, "image/") != 0 ||
            Name.compare(Name.size() - 4, 4, ".png") != 0 || Name.find("..") != std::string::npos ||
            Name.find_first_of("\\:|\r\n") != std::string::npos) return false;
        id_asset_read AssetID = Asset::OpenForRead(path);
        if(!AssetID) return false;
        const sint32 Size = Asset::Size(AssetID);
        if(Size < 45 || 1048576 < Size)
        {
            Asset::Close(AssetID);
            return false;
        }
        std::string Data(Size, '\0');
        Asset::Read(AssetID, (uint08*) &Data[0], Size);
        Asset::Close(AssetID);
        const auto* Raw = (const unsigned char*) Data.data();
        const unsigned char Signature[] = {137,80,78,71,13,10,26,10};
        for(sint32 i = 0; i < 8; ++i) if(Raw[i] != Signature[i]) return false;
        if(PrintBE32(Raw + 8) != 13 || Data.compare(12, 4, "IHDR") != 0) return false;
        const uint32 Width = PrintBE32(Raw + 16), Height = PrintBE32(Raw + 20);
        if(Width == 0 || Height == 0 || Width > 1024 || Height > 1024) return false;
        bool End = false;
        for(size_t Pos = 8; Pos + 12 <= Data.size();)
        {
            const uint32 Len = PrintBE32(Raw + Pos);
            if(Len > Data.size() - Pos - 12) return false;
            if(Data.compare(Pos + 4, 4, "IEND") == 0)
            {
                End = (Len == 0 && Pos + 12 == Data.size());
                break;
            }
            Pos += Len + 12;
        }
        if(!End) return false;
        id_bitmap Bitmap = Png().ToBmp((bytes) Raw, true);
        if(!Bitmap) return false;
        const sint32 SW = Bmp::GetWidth(Bitmap), SH = Bmp::GetHeight(Bitmap);
        if(SW <= 0 || SH <= 0 || (uint32) SW != Width || (uint32) SH != Height)
        {
            Bmp::Remove(Bitmap);
            return false;
        }
        // Keep the physical logo compact; fit 58mm (384-dot) and 80mm printers.
        const double Scale = std::min(1.0, std::min(288.0 / SW, 96.0 / SH));
        const sint32 W = std::max(1, (sint32) (SW * Scale));
        const sint32 H = std::max(1, (sint32) (SH * Scale));
        const auto* Pixels = (const Bmp::bitmappixel*) Bmp::GetBits(Bitmap);
        packet.append("\x1B\x61\x01\x1B\x33\x18", 6);
        for(sint32 Y = 0; Y < H; Y += 24)
        {
            packet.append("\x1B\x2A\x21", 3);
            packet += (char) (W & 255);
            packet += (char) (W >> 8);
            for(sint32 X = 0; X < W; ++X)
            for(sint32 K = 0; K < 3; ++K)
            {
                unsigned char Slice = 0;
                for(sint32 B = 0; B < 8; ++B)
                {
                    const sint32 DY = Y + K * 8 + B;
                    if(DY >= H) continue;
                    const sint32 SX = X * SW / W, SY = DY * SH / H;
                    const auto& Pixel = Pixels[(SH - 1 - SY) * SW + SX];
                    // Composite transparency over white, then threshold luminance.
                    const sint32 Gray = (299 * Pixel.r + 587 * Pixel.g + 114 * Pixel.b) / 1000;
                    const sint32 White = (Gray * Pixel.a + 255 * (255 - Pixel.a)) / 255;
                    if(White < 180) Slice |= (unsigned char) (0x80 >> B);
                }
                packet += (char) Slice;
            }
            packet += '\n';
        }
        packet.append("\x1B\x32\x1B\x61\x00", 5);
        Bmp::Remove(Bitmap);
        return true;
    }

    std::string HexPrint(const std::string& wire)
    {
        static const char Hex[] = "0123456789ABCDEF";
        std::string Result;
        Result.reserve(wire.size() * 2);
        for(unsigned char C : wire) {Result += Hex[C >> 4]; Result += Hex[C & 15];}
        return Result;
    }

    sint32 PrintNibble(char c)
    {
        if('0' <= c && c <= '9') return c - '0';
        if('A' <= c && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    // Only the worker owns its serial handle. 1 = host transmit buffer drained,
    // -1 = not sent, -2 = uncertain after attempting transmission.
    sint32 RunSerialPrint(buffer& self, Queue<buffer>& query, Queue<buffer>& answer, id_common common)
    {
        const String Args = String::FromBuffer(self);
        self = nullptr;
        const Strings Fields = String::Split(Args, '|');
        sint32 Result = -1;
        if(Fields.Count() == 3 && ValidPrintBaud(Parser::GetInt(Fields[1])) && PrintPortExists(Fields[0]))
        {
            const String& Hex = Fields[2];
            std::string Wire;
            bool Valid = (0 < Hex.Length() && Hex.Length() % 2 == 0 && Hex.Length() <= 2097152);
            for(sint32 i = 0; Valid && i < Hex.Length(); i += 2)
            {
                const sint32 A = PrintNibble(Hex[i]), B = PrintNibble(Hex[i + 1]);
                if(A < 0 || B < 0) Valid = false;
                else Wire += (char) ((A << 4) | B);
            }
            if(Valid)
            if(id_serial Serial = Platform::Serial::Open(Fields[0], Parser::GetInt(Fields[1])))
            {
                if(Platform::Serial::Connected(Serial) && Platform::Serial::WriteData(Serial, (bytes) Wire.data(), (sint32) Wire.size()))
                {
                    Result = -2;
                    Platform::Serial::WriteFlush(Serial);
                    // Allow queued serial output to progress before closing the port.
                    const sint32 WaitMsec = 1000 + (sint32) ((Wire.size() * 10000ULL + Parser::GetInt(Fields[1]) - 1) / Parser::GetInt(Fields[1]));
                    const uint64 Deadline = Platform::Utility::CurrentTimeMsec() + WaitMsec;
                    while(Platform::Serial::Connected(Serial) && Platform::Utility::CurrentTimeMsec() < Deadline)
                        Platform::Utility::Sleep(10, false, true, false);
                    // The existing void API cannot confirm that the transmit buffer is drained.
                }
                Platform::Serial::Close(Serial);
            }
        }
        BOSS_TRACE("[SERIAL PRINT] result=%d", Result);
        answer.Enqueue(String::FromInteger(Result).ToBuffer());
        return -1;
    }

    void CollectSerialPrint()
    {
        auto& S = PrintState();
        if(!S.task) return;
        buffer Answer = Tasking::GetAnswer(S.task);
        if(!Answer && Tasking::IsAlive(S.task)) return;
        if(!Answer) Answer = Tasking::GetAnswer(S.task);
        S.status = Answer? Parser::GetInt(String::FromBuffer(Answer)) : -2;
        Tasking::Release(S.task, true);
        S.task = nullptr;
    }
}

bool GlueDeviceChannel::Register(ZaySon& NewZayson, const ZayGlue::Bindings& bindings)
{
    const auto ConnectSerial = bindings.host.Find<bool(chars, sint32)>("channel.connect_serial");
    const auto CloseChannel = bindings.host.Find<void(chars)>("channel.close");
    const auto BuildPacket = bindings.host.Find<void(chars, uint08s&)>("channel.build_packet");
    const auto Write = bindings.host.Find<bool(chars, bytes, sint32)>("channel.write");
    const auto LogPacket = bindings.host.Find<void(chars, chars, bytes, sint32, chars)>("channel.log_packet");
    const auto Devices = bindings.host.Find<Map<String>&()>("device.bindings");
    const auto DevicesChanged = bindings.host.Find<void()>("device.changed");
    auto* view = bindings.view;
    if(!ConnectSerial || !CloseChannel || !BuildPacket || !Write ||
        !LogPacket || !Devices || !DevicesChanged || !view)
    {
        BOSS_TRACE("[device_channel] Missing required typed host operations/view");
        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////
    // attachserialonce
    NewZayson.AddGlue("attachserialonce", ZAY_DECLARE_GLUE(params)
    {
        Platform::Serial::AttachOnce();
    }, nullptr, "시리얼포트 권한추가(WASM전용)");

    ////////////////////////////////////////////////////////////////////////////////
    // connectserial
    NewZayson.AddGlue("connectserial", ZAY_DECLARE_GLUE(params, ConnectSerial, view)
    {
        if(1 <= params.ParamCount())
        {
            auto Port = params.Param(0).ToText();
            auto Baudrate = (1 < params.ParamCount())? params.Param(1).ToInteger() : -1;
            (*ConnectSerial)(Port, Baudrate);
            view->invalidate();
        }
    }, "[Port:'COM1']#[Baudrate:115200]", "시리얼포트 연결");

    ////////////////////////////////////////////////////////////////////////////////
    // closechannel
    NewZayson.AddGlue("closechannel", ZAY_DECLARE_GLUE(params, CloseChannel, view)
    {
        if(params.ParamCount() == 1)
        {
            auto Ch = params.Param(0).ToText();
            (*CloseChannel)(Ch);
            view->invalidate();
        }
    }, "[Ch:'COM1']", "채널 닫기");

    ////////////////////////////////////////////////////////////////////////////////
    // sendchannel
    NewZayson.AddGlue("sendchannel", ZAY_DECLARE_GLUE(params, BuildPacket, Write, LogPacket, view)
    {
        view->clearCapture();
        if(params.ParamCount() == 1)
        {
            auto Ch = params.Param(0).ToText();
            uint08s NewPacket;
            (*BuildPacket)(Ch, NewPacket);
            if(0 < NewPacket.Count())
            {
                if((*Write)(Ch, (bytes) &NewPacket[0], NewPacket.Count()))
                    (*LogPacket)(Ch, "(send CMD)", &NewPacket[0], NewPacket.Count(), "#800080");
                else (*LogPacket)(Ch, "(send-failed CMD)", &NewPacket[0], NewPacket.Count(), "#800000");
            }
            view->invalidate();
        }
    }, "[Ch:'COM1']", "채널로 패킷송신");

    ////////////////////////////////////////////////////////////////////////////////
    // adddevice
    NewZayson.AddGlue("adddevice", ZAY_DECLARE_GLUE(params, Devices, DevicesChanged, view)
    {
        if(params.ParamCount() == 1)
        {
            auto Ch = params.Param(0).ToText();
            if(Ch != "x")
            {
                String FindedDeviceName;
                for(sint32 i = 1; i < 1000; ++i)
                {
                    const String CurDeviceName = String::Format("%03d", i);
                    if(auto CurCh = (*Devices)().Access(CurDeviceName))
                    {
                        if(*CurCh == Ch)
                        {
                            FindedDeviceName = CurDeviceName;
                            break;
                        }
                    }
                    else if(FindedDeviceName.Length() == 0)
                        FindedDeviceName = CurDeviceName;
                }
                if(0 < FindedDeviceName.Length())
                {
                    (*Devices)()(FindedDeviceName) = Ch;
                    (*DevicesChanged)();
                }
                view->invalidate();
            }
        }
    }, "[Ch:'COM1']", "채널로 장치추가");

    ////////////////////////////////////////////////////////////////////////////////
    // subdevice
    NewZayson.AddGlue("subdevice", ZAY_DECLARE_GLUE(params, Devices, DevicesChanged, view)
    {
        if(params.ParamCount() == 1)
        {
            auto Ch = params.Param(0).ToText();
            for(sint32 i = 1; i < 1000; ++i)
            {
                const String CurDeviceName = String::Format("%03d", i);
                if(auto CurCh = (*Devices)().Access(CurDeviceName))
                if(*CurCh == Ch)
                {
                    (*Devices)().Remove(CurDeviceName);
                    (*DevicesChanged)();
                    break;
                }
            }
            view->invalidate();
        }
    }, "[Ch:'COM1']", "채널로 장치제거");

    ////////////////////////////////////////////////////////////////////////////////
    // serialprintnextport: OFF -> detected COM/device names -> OFF
    NewZayson.AddGlue("serialprintnextport", ZAY_DECLARE_GLUE(params)
    {
        if(!params.CanReturn()) return;
        String Result = "OFF";
        if(params.ParamCount() == 1 && LocalPrintSite())
        {
            const String Current = params.Param(0).ToText();
            const Strings Ports = Platform::Serial::GetAllNames();
            if(0 < Ports.Count())
            {
                Result = Ports[0];
                for(sint32 i = 0; i < Ports.Count(); ++i)
                if(Ports[i] == Current)
                {
                    Result = (i + 1 < Ports.Count())? Ports[i + 1] : String("OFF");
                    break;
                }
            }
        }
        params.Return(Result);
    }, "[Current:'OFF']", "시리얼 프린터 포트 순환 선택(OFF 포함)");

    NewZayson.AddGlue("serialprintnextbaud", ZAY_DECLARE_GLUE(params)
    {
        if(!params.CanReturn()) return;
        const sint32 Rates[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400};
        sint32 Result = 9600;
        if(params.ParamCount() == 1)
            for(sint32 i = 0; i < 9; ++i)
                if(Rates[i] == params.Param(0).ToInteger()) {Result = Rates[(i + 1) % 9]; break;}
        params.Return(String::FromInteger(Result));
    }, "[Current:9600]", "시리얼 통신속도 선택(장비 설정과 일치해야 함)");

    // Both document forms share the same process-wide serial worker and ticket lifecycle.
    const String PrintViewName = bindings.viewname;
    const auto PrintHost = bindings.host;
    const auto SubmitPrint = [PrintViewName, PrintHost](const String& port, sint32 baud,
        const String& logo, const String& title, const Strings& lines)->sint32
    {
        CollectSerialPrint();
        auto& S = PrintState();
        if(S.task || !PrintHost.IsAlive()) return -4;
        #if BOSS_WASM
            if(S.browser.Busy()) return -4;
        #endif
        if(!LocalPrintSite()) return -1;
        if(!ValidPrintBaud(baud) || !PrintPortExists(port) || title.Length() > 128) return -1;
        std::string Wire("\x1B\x40", 2);
        if(!AppendPrintLogo(Wire, logo))
            BOSS_TRACE("[SERIAL PRINT] optional logo missing/invalid; text only");
        Wire.append("\x1B\x61\x01\x1D\x21\x01", 6);
        AppendPrintLine(Wire, title, 42);
        Wire.append("\x1D\x21\x00\x1B\x61\x00", 6);
        Wire += std::string(42, '-') + '\n';
        for(sint32 i = 0; i < lines.Count(); ++i)
        {
            if(1024 < lines[i].Length()) return -1;
            AppendPrintLine(Wire, lines[i], 42);
            if(1048576 < Wire.size()) return -1;
        }
        Wire += std::string(42, '-') + "\n\n\n";
        Wire.append("\x1D\x56\x01", 3);
        if(1048576 < Wire.size()) return -1;
        #if BOSS_WASM
            if(S.browser_procedure == -1)
            {
                S.browser_procedure = Platform::AddProcedure(PE_100MSEC, PollBrowserSerialPrint);
                if(S.browser_procedure == -1) return -1;
            }
            S.browser.Start(PrintOwner(PrintViewName), PrintViewName, PrintHost, port, baud, Wire);
        #else
            const String Args = port + '|' + String::FromInteger(baud) + '|' + String(HexPrint(Wire).c_str());
            S.task = Tasking::Create(RunSerialPrint, Args.ToBuffer());
            if(!S.task) return -1;
        #endif
        S.owner = PrintOwner(PrintViewName);
        S.ticket = (S.ticket < 0x7FFFFFFE)? S.ticket + 1 : 1;
        S.status = 0;
        return S.ticket;
    };

    // serialprint: the original variadic text API remains compatible.
    NewZayson.AddGlue("serialprint", ZAY_DECLARE_GLUE(params, SubmitPrint)
    {
        if(!params.CanReturn()) return;
        if(params.ParamCount() < 4 || 64 < params.ParamCount()) {params.Return("-1"); return;}
        Strings Lines;
        for(sint32 i = 4; i < params.ParamCount(); ++i)
            Lines.AtAdding() = params.Param(i).ToText();
        params.Return(String::FromInteger(SubmitPrint(params.Param(0).ToText(), params.Param(1).ToInteger(),
            params.Param(2).ToText(), params.Param(3).ToText(), Lines)));
    }, "[Port:'COM1'][Baud:9600][LogoAsset:'OFF'][Title:'Receipt']#[Line:'Text']", "COM ESC/POS 한글 문서 비동기 전송, 티켓 반환");

    // serialprintlist: DOM.count and DOM.line0 ... DOM.lineN are ordinary text lines.
    // No application-specific fields or raw ESC/POS commands are accepted.
    NewZayson.AddGlue("serialprintlist", ZAY_DECLARE_GLUE(params, SubmitPrint, PrintViewName)
    {
        if(!params.CanReturn()) return;
        if(params.ParamCount() != 5 || !LocalPrintSite()) {params.Return("-1"); return;}
        const String Dom = params.Param(4).ToText();
        const String Prefix = "d." + PrintViewName + '.';
        if(Dom.Left(Prefix.Length()) != Prefix || Dom.Length() <= Prefix.Length())
        {params.Return("-1"); return;}
        const String Base = Dom.Offset(2);
        const sint64 Count = ZayWidgetDOM::GetValue(Base + ".count").ToInteger();
        if(Count < 0 || 1048576 < Count) {params.Return("-1"); return;}
        Strings Lines;
        sint64 Total = 0;
        for(sint32 i = 0; i < Count; ++i)
        {
            const String Key = Base + ".line" + String::FromInteger(i);
            if(!ZayWidgetDOM::ExistVariable(Key)) {params.Return("-1"); return;}
            const String Line = ZayWidgetDOM::GetValue(Key).ToText();
            Total += Line.Length() + 1;
            if(1024 < Line.Length() || 1048576 < Total) {params.Return("-1"); return;}
            Lines.AtAdding() = Line;
        }
        params.Return(String::FromInteger(SubmitPrint(params.Param(0).ToText(), params.Param(1).ToInteger(),
            params.Param(2).ToText(), params.Param(3).ToText(), Lines)));
    }, "[Port:'COM1'][Baud:9600][LogoAsset:'OFF'][Title:'Receipt'][TextDOM:'d.app.printdoc']", "DOM의 count/lineN 텍스트 목록 전체를 비동기 인쇄");

    NewZayson.AddGlue("serialprintstatus", ZAY_DECLARE_GLUE(params, PrintViewName, PrintHost)
    {
        if(!params.CanReturn()) return;
        CollectSerialPrint();
        auto& S = PrintState();
        sint32 Result = -4;
        if(PrintHost.IsAlive() && params.ParamCount() == 1 && S.owner == PrintOwner(PrintViewName) &&
            S.ticket == params.Param(0).ToInteger() && 0 < S.ticket)
            Result = S.status;
        params.Return(String::FromInteger(Result));
    }, "[Ticket:1]", "출력상태: 0 진행, 1 송신완료, -1 미송신, -2 송신결과 불명, -4 티켓오류");

    return true;
}
