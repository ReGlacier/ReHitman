#include <Glacier/Input/ZInputDevice.h>
#include <Glacier/Input/ZKeyboardWintel.h>
#include <Glacier/Input/ZSysInput.h>
#include <Tests/EngineFixture.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>

#include <cstring>

using namespace Glacier;

namespace
{
    class BufferedKeyboardDevice final : public IDirectInputDevice8A
    {
    public:
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void** object) noexcept override
        {
            *object = nullptr;
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() noexcept override { return 1; }
        ULONG STDMETHODCALLTYPE Release() noexcept override { return 1; }
        HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA, void*, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetProperty(REFGUID, LPDIPROPHEADER) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SetProperty(REFGUID, LPCDIPROPHEADER) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Acquire() noexcept override { return DI_OK; }
        HRESULT STDMETHODCALLTYPE Unacquire() noexcept override { return DI_OK; }
        HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD, void*) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetDeviceData(DWORD size, LPDIDEVICEOBJECTDATA events, DWORD* count, DWORD flags) noexcept override
        {
            EXPECT_EQ(size, sizeof(DIDEVICEOBJECTDATA));
            EXPECT_EQ(flags, 0u);
            EXPECT_GE(*count, PendingCount);
            if (*count < PendingCount)
                return DIERR_INVALIDPARAM;
            std::memcpy(events, Pending, PendingCount * sizeof(Pending[0]));
            *count = PendingCount;
            PendingCount = 0;
            ++Reads;
            return DI_OK;
        }
        HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SetEventNotification(HANDLE) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA, DWORD, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetDeviceInfo(LPDIDEVICEINSTANCEA) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE RunControlPanel(HWND, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE, DWORD, REFGUID) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE CreateEffect(REFGUID, LPCDIEFFECT, LPDIRECTINPUTEFFECT*, LPUNKNOWN) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE EnumEffects(LPDIENUMEFFECTSCALLBACKA, void*, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetEffectInfo(LPDIEFFECTINFOA, REFGUID) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetForceFeedbackState(DWORD*) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SendForceFeedbackCommand(DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK, void*, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Escape(LPDIEFFESCAPE) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Poll() noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SendDeviceData(DWORD, LPCDIDEVICEOBJECTDATA, DWORD*, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE EnumEffectsInFile(LPCSTR, LPDIENUMEFFECTSINFILECALLBACK, void*, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE WriteEffectToFile(LPCSTR, DWORD, LPDIFILEEFFECT, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE BuildActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SetActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA) noexcept override { return E_NOTIMPL; }

        void Queue(DWORD key, bool down)
        {
            ASSERT_LT(PendingCount, 2u);
            Pending[PendingCount++] = {key, down ? 0x80u : 0u, 0, 0, 0};
        }

        DIDEVICEOBJECTDATA Pending[2]{};
        DWORD PendingCount = 0;
        unsigned Reads = 0;
    };

    class KeyboardBufferedInputTest : public Tests::EngineFixture {};

    class TestInputDevice : public ZInputDevice
    {
    public:
        TestInputDevice(SysInput::EDeviceType type, int digitalCount, int analogCount)
            : ZInputDevice(type, digitalCount, analogCount)
        {
            name[0] = '\0';
        }

        void SetName(const char* value)
        {
            std::strncpy(name, value, sizeof(name));
            name[sizeof(name) - 1] = '\0';
        }

        void SetDigitalInfo(CtrlInfo* info)
        {
            m_diginf = info;
        }

        void SetAnalogInfo(CtrlInfo* info)
        {
            m_anainf = info;
        }

        bool Connected() override
        {
            return true;
        }
    };

    class TestSysInput : public ZSysInput
    {
    public:
        void SetActiveController(int) override
        {
        }

        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override
        {
            return 0;
        }

        void UnSetTimeoutCallback() override
        {
        }

        bool IsControllerConnected() override
        {
            return false;
        }
    };
}

TEST_F(KeyboardBufferedInputTest, HeldKeySurvivesEmptyAndUnrelatedBufferedUpdatesUntilKeyUp)
{
    BufferedKeyboardDevice device;
    ZKeyboardWintel keyboard(nullptr, GUID{}, "Test keyboard", "Buffered keyboard");
    keyboard.m_pDevice = &device;
    keyboard.m_bAcquired = true;
    keyboard.m_active = true;

    SysInterface().m_fRealTime = TIMETYPE(1);
    device.Queue(DIK_A, true);
    keyboard.Update();
    EXPECT_EQ(keyboard.DigitalState(DIK_A), 1);
    EXPECT_EQ(keyboard.DigitalHist(DIK_A, 0).secs, TIMETYPE(1).secs);

    SysInterface().m_fRealTime = TIMETYPE(2);
    keyboard.Update();
    EXPECT_EQ(keyboard.DigitalState(DIK_A), 1);
    EXPECT_EQ(keyboard.DigitalHist(DIK_A, 0).secs, TIMETYPE(1).secs);

    SysInterface().m_fRealTime = TIMETYPE(3);
    device.Queue(DIK_B, true);
    keyboard.Update();
    EXPECT_EQ(keyboard.DigitalState(DIK_A), 1);
    EXPECT_EQ(keyboard.DigitalState(DIK_B), 1);
    EXPECT_EQ(keyboard.DigitalHist(DIK_A, 0).secs, TIMETYPE(1).secs);

    SysInterface().m_fRealTime = TIMETYPE(4);
    device.Queue(DIK_B, false);
    keyboard.Update();
    EXPECT_EQ(keyboard.DigitalState(DIK_A), 1);
    EXPECT_EQ(keyboard.DigitalState(DIK_B), 0);
    EXPECT_EQ(keyboard.DigitalHist(DIK_B, 0).secs, TIMETYPE(4).secs);
    EXPECT_EQ(keyboard.DigitalHist(DIK_B, 1).secs, TIMETYPE(3).secs);

    SysInterface().m_fRealTime = TIMETYPE(5);
    device.Queue(DIK_A, true);
    keyboard.Update();
    EXPECT_EQ(keyboard.DigitalHist(DIK_A, 0).secs, TIMETYPE(1).secs);
    EXPECT_EQ(keyboard.DigitalHist(DIK_A, 1).secs, 0);

    SysInterface().m_fRealTime = TIMETYPE(6);
    device.Queue(DIK_A, false);
    keyboard.Update();
    EXPECT_EQ(keyboard.DigitalState(DIK_A), 0);
    EXPECT_EQ(keyboard.DigitalHist(DIK_A, 0).secs, TIMETYPE(6).secs);
    EXPECT_EQ(keyboard.DigitalHist(DIK_A, 1).secs, TIMETYPE(1).secs);
    EXPECT_EQ(device.Reads, 6u);
}

TEST(InputDevice, ControlNamesUseSentinelTerminatedTables)
{
    TestInputDevice device(SysInput::eKEYBOARD_TYPE, 4, 2);
    ZInputDevice::CtrlInfo digital[] = { { "fire", 1 }, { "jump", 3 }, {} };
    ZInputDevice::CtrlInfo analog[] = { { "x", 0 }, { "y", 1 }, {} };

    device.SetDigitalInfo(digital);
    device.SetAnalogInfo(analog);

    EXPECT_STREQ(device.DigitalName(1), "fire");
    EXPECT_STREQ(device.DigitalName(3), "jump");
    EXPECT_EQ(device.DigitalName(2), nullptr);
    EXPECT_EQ(device.DigitalId("jump"), 3);
    EXPECT_EQ(device.DigitalId("missing"), -1);

    EXPECT_STREQ(device.AnalogName(0), "x");
    EXPECT_STREQ(device.AnalogName(1), "y");
    EXPECT_EQ(device.AnalogName(2), nullptr);
    EXPECT_EQ(device.AnalogId("y"), 1);
    EXPECT_EQ(device.AnalogId("missing"), -1);
}

TEST(InputDevice, DigitalSamplesTrackStateAndHistory)
{
    TestInputDevice device(SysInput::eMOUSE_TYPE, 2, 0);

    device.buttonSample(1, true, TIMETYPE(1));
    EXPECT_EQ(device.DigitalState(1), 1);
    EXPECT_EQ(device.DigitalHist(1, 0).secs, TIMETYPE(1).secs);
    EXPECT_EQ(device.DigitalHist(1, 1).secs, 0);

    device.buttonSample(1, true, TIMETYPE(2));
    EXPECT_EQ(device.DigitalHist(1, 0).secs, TIMETYPE(1).secs);

    device.buttonSample(1, false, TIMETYPE(3));
    EXPECT_EQ(device.DigitalState(1), 0);
    EXPECT_EQ(device.DigitalHist(1, 0).secs, TIMETYPE(3).secs);
    EXPECT_EQ(device.DigitalHist(1, 1).secs, TIMETYPE(1).secs);
}

TEST(InputDevice, AnalogSamplingSupportsAbsoluteAndRelativeMotion)
{
    TestInputDevice device(SysInput::eGAMECONTROL_TYPE, 0, 2);

    device.AnalogSample(0, 0.25f);
    EXPECT_FLOAT_EQ(device.AnalogState(0), 0.25f);
    EXPECT_FLOAT_EQ(device.AnalogMotion(0), 0.25f);

    device.AnalogSample(0, 0.75f);
    EXPECT_FLOAT_EQ(device.AnalogState(0), 0.75f);
    EXPECT_FLOAT_EQ(device.AnalogMotion(0), 0.5f);

    device.AnalogMotionSample(1, 2.0f);
    device.AnalogMotionSample(1, -0.5f);
    // PC 0x4493B0: AnalogMotion keeps the last raw sample, AnalogState accumulates.
    EXPECT_FLOAT_EQ(device.AnalogMotion(1), -0.5f);
    EXPECT_FLOAT_EQ(device.AnalogState(1), 1.5f);
}

TEST(InputDevice, ResetTablesClearsDigitalHistoryAndAnalogState)
{
    TestInputDevice device(SysInput::eGAMECONTROL_TYPE, 2, 2);

    device.buttonSample(0, true, TIMETYPE(1));
    device.buttonSample(0, false, TIMETYPE(2));
    device.AnalogSample(0, 0.75f);
    device.AnalogMotionSample(1, 1.5f);

    device.ResetTables(true);

    EXPECT_EQ(device.DigitalState(0), 0);
    EXPECT_EQ(device.DigitalHist(0, 0).secs, 0);
    EXPECT_EQ(device.DigitalHist(0, 1).secs, 0);
    EXPECT_FLOAT_EQ(device.AnalogState(0), 0.0f);
    EXPECT_FLOAT_EQ(device.AnalogMotion(0), 0.0f);
    EXPECT_FLOAT_EQ(device.AnalogState(1), 0.0f);
    EXPECT_FLOAT_EQ(device.AnalogMotion(1), 0.0f);
}

TEST(SysInput, DeviceLookupAndNaming)
{
    TestSysInput input;
    auto* mouse = ZUniMemory::New<TestInputDevice>(SysInput::eMOUSE_TYPE, 1, 0);
    auto* keyboard = ZUniMemory::New<TestInputDevice>(SysInput::eKEYBOARD_TYPE, 1, 0);
    auto* pad0 = ZUniMemory::New<TestInputDevice>(SysInput::eGAMECONTROL_TYPE, 1, 0);
    auto* pad1 = ZUniMemory::New<TestInputDevice>(SysInput::eGAMECONTROL_TYPE, 1, 0);

    mouse->SetName("Mouse Device");
    keyboard->SetName("Keyboard Device");
    pad0->SetName("Pad Zero");
    pad1->SetName("Pad One");

    ASSERT_EQ(input.AddDevice(mouse), 1);
    ASSERT_EQ(input.AddDevice(keyboard), 1);
    ASSERT_EQ(input.AddDevice(pad0), 1);
    ASSERT_EQ(input.AddDevice(pad1), 1);

    EXPECT_STREQ(input.GetDeviceName(0), "ms");
    EXPECT_STREQ(input.GetDeviceName(1), "kb");
    EXPECT_STREQ(input.GetDeviceName(2), "gc");
    EXPECT_STREQ(input.GetDeviceName(3), "gc1");

    EXPECT_EQ(input.GetDeviceIdByName("mouse"), 0);
    EXPECT_EQ(input.GetDeviceIdByName("keyboard"), 1);
    EXPECT_EQ(input.GetDeviceIdByName("gc"), 2);
    EXPECT_EQ(input.GetDeviceIdByName("gc1"), 3);
    EXPECT_EQ(input.GetDeviceIdByName("Pad One"), 3);
    EXPECT_EQ(input.GetNthDevice(SysInput::eGAMECONTROL_TYPE, 1), 3);
    EXPECT_EQ(input.GetDeviceIdByPtr(pad0), 2);

    ASSERT_EQ(input.DeleteDevice(keyboard), 1);
    ZUniMemory::Delete(keyboard);
    EXPECT_EQ(input.GetDeviceIdByPtr(pad0), 1);
    EXPECT_EQ(pad0->m_iDeviceID, 1);
}
