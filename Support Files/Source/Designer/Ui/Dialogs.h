// Small modal questions: unsaved changes, confirmations, a text question,
// and the common file dialogs.
#pragma once
#include <string>
#include <vector>
#include <functional>
#include <windows.h>

namespace fz { class Panel; }

namespace fz::dialogs {

enum class Unsaved { Save, SaveAs, SaveExport, SaveAsExport, Clear, Cancel };
// Self-test only: the answer the next dialog gives at once (without showing); cleared when used.
inline int g_testUnsaved = -1;          // an Unsaved value
inline std::wstring g_testFile;          // OpenFile / SaveFile
inline std::wstring g_testText;          // AskText
inline std::wstring g_testLastPrompt;    // the prompt AskText was given while answered by the test
inline std::vector<std::wstring> g_testTexts;   // AskText, several in a row (used front first, before g_testText)
inline bool g_testNoOpen = false;        // never open Explorer (Share, Presets: Open the folder)
inline int g_testConfirm = -1;           // Confirm: 1 = Yes, 0 = No
inline std::wstring g_testLastQuestion;  // the question Confirm was asked
inline bool g_testInfo = false;          // Info / Choose answer their first button at once ...
inline std::vector<std::wstring> g_testInfoSeen;   // ... and keep what they said
inline std::wstring g_testFolder;        // PickFolder
// Self-test: called with each Formalize dialog window as it opens (it can click a button through
// the window's own controls); the dialog then returns at once if a button was pressed.
inline std::function<void(Panel&)> g_testDialog;
inline std::vector<std::wstring> g_testDialogSeen;
inline std::vector<std::wstring> g_testDialogUnanswered;   // dialogs the test's hook left open
Unsaved UnsavedChanges(HWND owner);
bool Confirm(HWND owner, const std::wstring& title, const std::wstring& question);
int Choose(HWND owner, const std::wstring& title, const std::wstring& text, const std::vector<std::wstring>& buttons);
void Info(HWND owner, const std::wstring& title, const std::wstring& text);
std::wstring AskText(HWND owner, const std::wstring& title, const std::wstring& prompt, const std::wstring& start);
std::wstring OpenFile(HWND owner, const std::wstring& folder, const wchar_t* filterName = L"Formalize Project File",
                      const wchar_t* filterSpec = L"*.fpf");
std::wstring SaveFile(HWND owner, const std::wstring& startPath);
std::wstring PickFolder(HWND owner, const std::wstring& title, const std::wstring& start);
void RunExport(HWND owner);   // set by the export code

} // namespace fz::dialogs
