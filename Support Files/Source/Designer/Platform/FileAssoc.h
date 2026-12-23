// File icons and "open with" for the Formalize extensions (checklist 0.5, 1.17),
// without an installer: written under HKEY_CURRENT_USER only when the user asks
// in Options, and removed the same way.
#pragma once

namespace fz::fileassoc {

bool IsRegistered();
bool Register();     // .fpf .fbf .faf .fdpi .fbpi .fapi -> this exe, icons from Support Files\Icons
bool Unregister();

} // namespace fz::fileassoc
