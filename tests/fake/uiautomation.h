// SPDX-License-Identifier: GPL-3.0-or-later
// A stand-in for UI Automation: its numbers, and as much of its interfaces as win/screen.cpp calls.
#pragma once
#include "windows.h"

using CONTROLTYPEID = int;
using PROPERTYID = int;
using PATTERNID = int;
using UIA_HWND = void*;
using REFIID = int;
enum TreeScope { TreeScope_Descendants = 4 };

enum : CONTROLTYPEID {
    UIA_ButtonControlTypeId = 50000, UIA_CheckBoxControlTypeId = 50002, UIA_ComboBoxControlTypeId = 50003, UIA_EditControlTypeId = 50004, UIA_HyperlinkControlTypeId = 50005,
    UIA_ImageControlTypeId = 50006, UIA_ListItemControlTypeId = 50007, UIA_ListControlTypeId = 50008, UIA_MenuControlTypeId = 50009, UIA_MenuBarControlTypeId = 50010, UIA_MenuItemControlTypeId = 50011,
    UIA_RadioButtonControlTypeId = 50013, UIA_SliderControlTypeId = 50015, UIA_SpinnerControlTypeId = 50016, UIA_TabControlTypeId = 50018, UIA_TabItemControlTypeId = 50019,
    UIA_TextControlTypeId = 50020, UIA_ToolBarControlTypeId = 50021, UIA_TreeControlTypeId = 50023, UIA_TreeItemControlTypeId = 50024, UIA_CustomControlTypeId = 50025,
    UIA_GroupControlTypeId = 50026, UIA_DataGridControlTypeId = 50028, UIA_SplitButtonControlTypeId = 50031, UIA_WindowControlTypeId = 50032, UIA_PaneControlTypeId = 50033,
    UIA_TableControlTypeId = 50036, UIA_TitleBarControlTypeId = 50037
};
enum : PROPERTYID {
    UIA_RuntimeIdPropertyId = 30000, UIA_BoundingRectanglePropertyId = 30001, UIA_ControlTypePropertyId = 30003, UIA_NamePropertyId = 30005, UIA_AcceleratorKeyPropertyId = 30006,
    UIA_AccessKeyPropertyId = 30007, UIA_HasKeyboardFocusPropertyId = 30008, UIA_IsKeyboardFocusablePropertyId = 30009, UIA_IsEnabledPropertyId = 30010, UIA_AutomationIdPropertyId = 30011,
    UIA_ClassNamePropertyId = 30012, UIA_HelpTextPropertyId = 30013, UIA_IsControlElementPropertyId = 30016, UIA_NativeWindowHandlePropertyId = 30020, UIA_IsOffscreenPropertyId = 30022,
    UIA_FrameworkIdPropertyId = 30024, UIA_IsExpandCollapsePatternAvailablePropertyId = 30028, UIA_IsInvokePatternAvailablePropertyId = 30031, UIA_IsValuePatternAvailablePropertyId = 30043,
    UIA_ValueIsReadOnlyPropertyId = 30046, UIA_LegacyIAccessibleChildIdPropertyId = 30091
};
enum : PATTERNID { UIA_InvokePatternId = 10000, UIA_ValuePatternId = 10002, UIA_TextPatternId = 10014 };
enum : int { CLSID_CUIAutomation, IID_IUIAutomation, IID_IUIAutomationInvokePattern, IID_IUIAutomationTextPattern, IID_IUIAutomationValuePattern };

struct IUnknown { virtual unsigned Release() = 0; protected: ~IUnknown() = default; };
struct IUIAutomationCacheRequest : IUnknown { virtual HRESULT AddProperty(PROPERTYID p) = 0; };
struct IUIAutomationCondition : IUnknown {};
struct IUIAutomationElementArray;
struct IUIAutomationElement : IUnknown {
    virtual HRESULT GetRuntimeId(SAFEARRAY** id) = 0;
    virtual HRESULT get_CachedName(BSTR* s) = 0;
    virtual HRESULT get_CachedClassName(BSTR* s) = 0;
    virtual HRESULT get_CachedAutomationId(BSTR* s) = 0;
    virtual HRESULT get_CachedFrameworkId(BSTR* s) = 0;
    virtual HRESULT get_CachedAccessKey(BSTR* s) = 0;
    virtual HRESULT get_CachedAcceleratorKey(BSTR* s) = 0;
    virtual HRESULT get_CachedHelpText(BSTR* s) = 0;
    virtual HRESULT get_CachedControlType(CONTROLTYPEID* t) = 0;
    virtual HRESULT get_CurrentBoundingRectangle(RECT* r) = 0;
    virtual HRESULT get_CachedBoundingRectangle(RECT* r) = 0;
    virtual HRESULT get_CachedIsEnabled(BOOL* b) = 0;
    virtual HRESULT get_CachedIsOffscreen(BOOL* b) = 0;
    virtual HRESULT get_CachedIsKeyboardFocusable(BOOL* b) = 0;
    virtual HRESULT get_CachedIsControlElement(BOOL* b) = 0;
    virtual HRESULT get_CachedNativeWindowHandle(UIA_HWND* w) = 0;
    virtual HRESULT GetCachedPropertyValue(PROPERTYID p, VARIANT* v) = 0;
    virtual HRESULT GetCurrentPropertyValue(PROPERTYID p, VARIANT* v) = 0;
    virtual HRESULT get_CurrentClassName(BSTR* s) = 0;
    virtual HRESULT get_CurrentControlType(CONTROLTYPEID* t) = 0;
    virtual HRESULT get_CurrentIsEnabled(BOOL* b) = 0;
    virtual HRESULT get_CurrentIsOffscreen(BOOL* b) = 0;
    virtual HRESULT get_CurrentNativeWindowHandle(UIA_HWND* w) = 0;
    virtual HRESULT GetCurrentPatternAs(PATTERNID p, REFIID as, void** out) = 0;
    virtual HRESULT FindAll(TreeScope scope, IUIAutomationCondition* c, IUIAutomationElementArray** out) = 0;
    virtual HRESULT FindAllBuildCache(TreeScope scope, IUIAutomationCondition* c, IUIAutomationCacheRequest* wants, IUIAutomationElementArray** out) = 0;
};
struct IUIAutomationElementArray : IUnknown {
    virtual HRESULT get_Length(int* n) = 0;
    virtual HRESULT GetElement(int i, IUIAutomationElement** e) = 0;
};
struct IUIAutomationTreeWalker : IUnknown {
    virtual HRESULT GetFirstChildElementBuildCache(IUIAutomationElement* e, IUIAutomationCacheRequest* wants, IUIAutomationElement** out) = 0;
    virtual HRESULT GetNextSiblingElementBuildCache(IUIAutomationElement* e, IUIAutomationCacheRequest* wants, IUIAutomationElement** out) = 0;
    virtual HRESULT GetParentElement(IUIAutomationElement* e, IUIAutomationElement** out) = 0;
};
struct IUIAutomation : IUnknown {
    virtual HRESULT CreateCacheRequest(IUIAutomationCacheRequest** out) = 0;
    virtual HRESULT get_ControlViewWalker(IUIAutomationTreeWalker** out) = 0;
    virtual HRESULT ElementFromHandle(UIA_HWND w, IUIAutomationElement** out) = 0;
    virtual HRESULT ElementFromHandleBuildCache(UIA_HWND w, IUIAutomationCacheRequest* wants, IUIAutomationElement** out) = 0;
    virtual HRESULT GetFocusedElementBuildCache(IUIAutomationCacheRequest* wants, IUIAutomationElement** out) = 0;
    virtual HRESULT CreatePropertyCondition(PROPERTYID p, VARIANT v, IUIAutomationCondition** out) = 0;
    virtual HRESULT CompareElements(IUIAutomationElement* a, IUIAutomationElement* b, BOOL* same) = 0;
};
struct IUIAutomationInvokePattern : IUnknown { virtual HRESULT Invoke() = 0; };
struct IUIAutomationTextRange : IUnknown { virtual HRESULT GetText(int most, BSTR* s) = 0; };
struct IUIAutomationTextPattern : IUnknown { virtual HRESULT get_DocumentRange(IUIAutomationTextRange** out) = 0; };
struct IUIAutomationValuePattern : IUnknown { virtual HRESULT get_CurrentValue(BSTR* s) = 0; };
