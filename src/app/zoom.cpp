// Zoom: the engine does it and says nothing, and forgets it on the next page. Peek shows it, keeps it for the site, and gives it to the site's next page.
#include "app/shared.h"
#include "app/window.h"
#include "browser/zoom.h"
#include "common/text.h"
#include "ui/save_panel.h"
#include "ui/zoom_pill.h"
#include <cmath>

static bool same(double a, double b) { return std::fabs(a - b) < .005; }
static void keep(Shared& s, const std::wstring& url, double z) { if (s.zooms.set(url, z)) saveLater(s.data + L"\\zoom.txt", toUtf8(s.zooms.text())); }
// The engine's own zoom only lasts for the page it was done on. Setting the same number again makes it the tab's, so the site's next page comes in at once at that size.
void Window::zoomed(const TabPtr& t) {
    double z = 1; if (!t->ctl || FAILED(t->ctl->get_ZoomFactor(&z)) || same(z, t->zoom)) return; if (t->url.empty() || t->home) { showZoom(t, z, false); return; }
    t->zoom = z; t->ctl->put_ZoomFactor(z); if (!t->secret) keep(s_, t->url, z); showZoom(t, z, false);
}
void Window::zoomTo(const TabPtr& t, double z) { if (!t->ctl) return; t->zoom = z; t->ctl->put_ZoomFactor(z); if (!t->secret && !t->url.empty() && !t->home) keep(s_, t->url, z); showZoom(t, z, false); }
// A new page has arrived: at the size its site has. Nothing is shown, the user didn't change anything.
void Window::zoomFor(const TabPtr& t) { if (!t->ctl || t->home || t->url.empty()) return; double z = t->secret && zoomKey(t->url) == t->zoomSite ? t->zoom : s_.zooms.of(t->url); t->zoomSite = zoomKey(t->url); if (same(z, t->zoom)) return; t->zoom = z; t->ctl->put_ZoomFactor(z); }
void Window::showZoom(const TabPtr& t, double z, bool stay) {
    if (float_ || !shows(t) || s_.quiet) return; RECT r = viewRect(t); float s = scaleOf(h_); POINT o{ r.right - (LONG)(8 * s), r.top + (LONG)(6 * s) }; ClientToScreen(h_, &o); if (savePanelOwner() == h_) o.x -= (LONG)(380 * s);   // beside the downloads list, not over it
    showZoomPill(h_, o, z, stay, [this, t](int way) { if (t->win != this || !t->ctl) return; double now = 1; t->ctl->get_ZoomFactor(&now); zoomTo(t, way ? zoomStep(now, way) : 1); });
}
