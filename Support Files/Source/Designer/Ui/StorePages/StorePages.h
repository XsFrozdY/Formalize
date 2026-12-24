// What the Store window's pages share. Every page is a file of its own beside this one.
#pragma once
#include "Ui/StorePanel.h"
#include "Doc/Document.h"
#include "Store/StoreMade.h"
#include "Data/UploadRules.h"
#include "App.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Render/Gfx.h"
#include "Store/Meta.h"
#include "Store/Standing.h"
#include "Upload/identity.h"
#include "Core/Installed.h"
#include "Core/Report.h"
#include "Export/Export.h"
#include "Ui/Dialogs.h"
#include "Ui/WindowFrame.h"
#include "Ui/PopupMenu.h"
#include "Ui/Theme.h"
#include <d2d1.h>
#include <wincodec.h>
#include <algorithm>
#include <ctime>
#include <filesystem>

namespace fz {

const UINT kWmStore = WM_APP + 47;
const double kTop = 46;

std::string NowIso();
std::wstring When(const std::string& iso);
std::wstring Bytes(double b);
Color Fade(Color c, float a);
// The Verified badge: Formalize's logo as a seal, with a tick. Returns how wide it is.
double DrawBadge(Gfx& g, double x, double middle, double size);
extern const wchar_t* const kPublic;   // what every place with messages says
std::wstring Lower(std::wstring s);
void QueueAndSend(StorePanel* p, store::OutboxItem item, const std::string& done);

} // namespace fz
