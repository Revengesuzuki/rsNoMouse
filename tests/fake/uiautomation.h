// SPDX-License-Identifier: GPL-3.0-or-later
// A stand-in for UI Automation: the numbers of the control types, and names for what win/screen.h keeps.
#pragma once

using CONTROLTYPEID = int;
struct IUnknown { void Release() {} };
struct IUIAutomation : IUnknown {};
struct IUIAutomationElement : IUnknown {};
struct IUIAutomationCacheRequest : IUnknown {};
struct IUIAutomationTreeWalker : IUnknown {};

enum : CONTROLTYPEID {
    UIA_ButtonControlTypeId = 50000, UIA_CheckBoxControlTypeId = 50002, UIA_ComboBoxControlTypeId = 50003, UIA_EditControlTypeId = 50004, UIA_HyperlinkControlTypeId = 50005,
    UIA_ListControlTypeId = 50008, UIA_MenuBarControlTypeId = 50010, UIA_RadioButtonControlTypeId = 50013, UIA_SliderControlTypeId = 50015, UIA_SpinnerControlTypeId = 50016,
    UIA_TabControlTypeId = 50018, UIA_TreeControlTypeId = 50023, UIA_DataGridControlTypeId = 50028, UIA_SplitButtonControlTypeId = 50031, UIA_WindowControlTypeId = 50032,
    UIA_TitleBarControlTypeId = 50037
};
