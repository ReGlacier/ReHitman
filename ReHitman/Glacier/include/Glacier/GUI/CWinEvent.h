#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/GUI/ZWinEvents.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/CBaseEvent.h>

#include <cstring>

namespace Glacier
{
    template <typename T> class CWinEvent : public CBaseEvent<T>
    {
    public:
        //vtbl
        int Command(ZMSGID command, ZDATA data) override;
        virtual ZWINDOWS* GetSystem();
        virtual bool WndMessage(ZWMEVENT* pEvent);
        virtual bool OnCommand(uint32_t lMsg);
        virtual bool OnMouseMove(float* pPos);
        virtual bool OnKeyUp(uint32_t);
        virtual bool OnKeyDown(uint32_t);
        virtual bool OnKeyPress(uint32_t);
        virtual bool OnFocusReceived(uint32_t);
        virtual bool OnFocusLost(uint32_t);
        virtual bool OnClick(float x, float y);
        virtual bool OnWindowOpen(uint32_t, bool bPush);
        virtual bool OnWindowClose(uint32_t, bool bPop);
        virtual bool OnSliderChange(ZREF rSlider, uint32_t iValue);
        virtual bool OnFocusChanged(uint32_t, uint32_t);
    };

    template <typename T>
    int CWinEvent<T>::Command(ZMSGID command, ZDATA data)
    {
        // VERIFIED WITH PC AT 0x566840
        if (command == 0x8000)
        {
            auto* event = static_cast<ZWMEVENT*>(data);
            if (WndMessage(event))
                event->Return = true;
        }
        return 0;
    }

    template <typename T>
    ZWINDOWS* CWinEvent<T>::GetSystem()
    {
        ZASSERT(this->m_pBaseGeom);
        return static_cast<T*>(this->m_pBaseGeom)->GetSystem();
    }

    template <typename T>
    bool CWinEvent<T>::WndMessage(ZWMEVENT* pEvent)
    {
        // VERIFIED WITH PC AT 0x65DBC0
        switch (pEvent->Message)
        {
        case ZWM_COMMAND:
            return OnCommand(static_cast<uint32_t>(pEvent->Param1));
        case ZWM_MOUSEMOVE:
        {
            float position[2];
            std::memcpy(position, &pEvent->Param1, sizeof(position));
            return OnMouseMove(position);
        }
        case ZWM_KEYDOWN:
            return OnKeyDown(static_cast<uint32_t>(pEvent->Param1))
                || OnKeyPress(static_cast<uint32_t>(pEvent->Param1));
        case ZWM_KEYREPEAT:
            return OnKeyPress(static_cast<uint32_t>(pEvent->Param1));
        case ZWM_KEYUP:
            return OnKeyUp(static_cast<uint32_t>(pEvent->Param1));
        case ZWM_FOCUSRECEIVED:
            return OnFocusReceived(static_cast<uint32_t>(pEvent->Param1));
        case ZWM_FOCUSLOST:
            return OnFocusLost(static_cast<uint32_t>(pEvent->Param1));
        case ZWM_CLICK:
        {
            float position[2];
            std::memcpy(position, &pEvent->Param1, sizeof(position));
            return OnClick(position[0], position[1]);
        }
        case ZWM_WINDOWOPEN:
            return OnWindowOpen(static_cast<uint32_t>(pEvent->Param1), pEvent->Param2 != 0);
        case ZWM_WINDOWCLOSE:
            return OnWindowClose(static_cast<uint32_t>(pEvent->Param1), pEvent->Param2 != 0);
        case ZWN_SLIDERCHANGE:
            return OnSliderChange(static_cast<ZREF>(pEvent->Param1), static_cast<uint32_t>(pEvent->Param2));
        case ZWN_FOCUSCHANGED:
            return OnFocusChanged(static_cast<uint32_t>(pEvent->Param1), static_cast<uint32_t>(pEvent->Param2));
        default:
            return false;
        }
    }

    template <typename T> bool CWinEvent<T>::OnCommand(uint32_t) { return false; }
    template <typename T> bool CWinEvent<T>::OnMouseMove(float*) { return false; }
    template <typename T> bool CWinEvent<T>::OnKeyUp(uint32_t) { return false; }
    template <typename T> bool CWinEvent<T>::OnKeyDown(uint32_t) { return false; }
    template <typename T> bool CWinEvent<T>::OnKeyPress(uint32_t) { return false; }
    template <typename T> bool CWinEvent<T>::OnFocusReceived(uint32_t) { return false; }
    template <typename T> bool CWinEvent<T>::OnFocusLost(uint32_t) { return false; }
    template <typename T> bool CWinEvent<T>::OnClick(float, float) { return false; }
    template <typename T> bool CWinEvent<T>::OnWindowOpen(uint32_t, bool) { return false; }
    template <typename T> bool CWinEvent<T>::OnWindowClose(uint32_t, bool) { return false; }
    template <typename T> bool CWinEvent<T>::OnSliderChange(ZREF, uint32_t) { return false; }
    template <typename T> bool CWinEvent<T>::OnFocusChanged(uint32_t, uint32_t) { return false; }
}
