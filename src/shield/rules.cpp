#include "shield/rules.h"
#include "browser/address.h"
#include "common/text.h"
#include "vault/accounts.h"
#include <algorithm>
#include <set>

static const wchar_t* const kNames[] = { L"Off", L"Light", L"Strong", L"Aggressive" };
const wchar_t* levelName(Guard l) { return kNames[(int)l]; }
Guard levelOf(const std::wstring& n, Guard otherwise) { for (int i = 0; i < 4; i++) if (n == kNames[i]) return (Guard)i; return otherwise; }

static bool hostLike(const std::wstring& h) { if (h.empty() || h.size() > 253 || h[0] == L'.' || h.back() == L'.') return false; for (wchar_t c : h) if (!(c >= L'a' && c <= L'z') && !(c >= L'0' && c <= L'9') && c != L'.' && c != L'-' && c != L'_') return false; return true; }
std::wstring shieldHost(const std::wstring& url) { if (!startsWith(url, L"http://") && !startsWith(url, L"https://")) return L""; auto h = lower(siteOf(url)); if (size_t p = h.find(L':'); p != std::wstring::npos) h = h.substr(0, p); return hostLike(h) ? h : L""; }

ShieldState readShield(const std::string& text) {
    ShieldState s; s.sites = { { L"localhost", Guard::Off }, { L"127.0.0.1", Guard::Off } }; Json j; if (!Json::parse(text, j) || j.kind != Json::Object) return s;   // a filter must never hide part of a mock
    s.sites.clear(); s.start = levelOf(j[L"start"].text, s.start); for (auto& [h, l] : j[L"sites"].fields) if (hostLike(h)) s.sites[h] = levelOf(l.text, Guard::Strong);
    auto on = [&](const wchar_t* k, bool& b) { if (j[k].kind == Json::Bool) b = j[k].flag; };
    on(L"links", s.links); on(L"scam", s.scam); on(L"cookies", s.cookies); on(L"social", s.social); on(L"traps", s.traps); on(L"nag", s.nag); on(L"ads", s.ads); on(L"trackers", s.trackers); on(L"radar", s.radar); on(L"malware", s.malware); on(L"moved", s.moved);
    for (auto& v : j[L"regions"].items) s.regions.push_back(v.text); for (auto& v : j[L"lists"].items) if (startsWith(v.text, L"https://")) s.lists.push_back(v.text);
    for (auto& v : j[L"learned"].items) { Lesson l{ v[L"kind"].text, v[L"site"].text, v[L"ad"].text, (int)v[L"stopped"].number, v[L"everywhere"].flag }; if (!l.kind.empty() && (l.ad.empty() || hostLike(l.ad))) s.learned.push_back(l); }
    return s;
}
std::string writeShield(const ShieldState& s) {
    auto yes = [](bool b) { return std::wstring(b ? L"true" : L"false"); }; auto list = [](const std::vector<std::wstring>& v) { std::wstring o = L"["; for (auto& x : v) o += (o.size() > 1 ? L"," : L"") + jsonQuote(x); return o + L"]"; };
    std::wstring o = L"{\"start\":" + jsonQuote(levelName(s.start)) + L",\"sites\":{"; bool first = true; for (auto& [h, l] : s.sites) { o += (first ? L"" : L",") + jsonQuote(h) + L":" + jsonQuote(levelName(l)); first = false; }
    o += L"},\"links\":" + yes(s.links) + L",\"scam\":" + yes(s.scam) + L",\"cookies\":" + yes(s.cookies) + L",\"social\":" + yes(s.social) + L",\"traps\":" + yes(s.traps) + L",\"nag\":" + yes(s.nag) + L",\"ads\":" + yes(s.ads) + L",\"trackers\":" + yes(s.trackers) + L",\"radar\":" + yes(s.radar) + L",\"malware\":" + yes(s.malware) + L",\"moved\":" + yes(s.moved);
    o += L",\"regions\":" + list(s.regions) + L",\"lists\":" + list(s.lists) + L",\"learned\":["; first = true;
    for (auto& l : s.learned) { o += (first ? L"" : L",") + std::wstring(L"{\"kind\":") + jsonQuote(l.kind) + L",\"site\":" + jsonQuote(l.site) + L",\"ad\":" + jsonQuote(l.ad) + L",\"stopped\":" + std::to_wstring(l.stopped) + L",\"everywhere\":" + yes(l.everywhere) + L"}"; first = false; }
    return toUtf8(o + L"]}");
}
Guard levelFor(const ShieldState& s, const std::wstring& url, std::wstring* by) {
    if (by) by->clear(); auto h = shieldHost(url); if (h.empty()) return Guard::Off;
    for (auto k = h; !k.empty();) { if (auto i = s.sites.find(k); i != s.sites.end()) { if (by) *by = k; return i->second; } size_t d = k.find(L'.'); if (d == std::wstring::npos) break; k = k.substr(d + 1); }
    return s.start;
}
void setLevel(ShieldState& s, const std::wstring& host, Guard l) { if (!hostLike(host)) return; s.sites.erase(host); if (levelFor(s, L"https://" + host) != l) s.sites[host] = l; }
void learn(ShieldState& s, const Lesson& l) { for (auto& o : s.learned) if (o.kind == l.kind && o.site == l.site && o.ad == l.ad) { o.everywhere = l.everywhere; return; } s.learned.push_back(l); }
bool learned(const ShieldState& s, const std::wstring& kind, const std::wstring& site) { return std::any_of(s.learned.begin(), s.learned.end(), [&](auto& l) { return l.kind == kind && (l.everywhere || l.site == site); }); }

bool readRadar(const std::string& text, Radar& out) {
    Json j; if (!Json::parse(text, j) || j[L"trackers"].fields.size() < 100) return false; Radar r;
    for (auto& [name, e] : j[L"entities"].fields) for (auto& d : e[L"domains"].items) r.sites[name].push_back(d.text);
    for (auto& [host, t] : j[L"trackers"].fields) {
        if (!hostLike(host)) continue; auto& o = t[L"owner"]; auto who = o[L"ownedBy"].text.empty() ? o[L"name"].text : o[L"ownedBy"].text; auto show = o[L"displayName"].text; if (size_t p = show.find(L" ("); p != std::wstring::npos) show = show.substr(0, p); r.owner[host] = show.empty() ? who : show;
        if (t[L"default"].text == L"block" && t[L"rules"].items.empty()) r.block[who].push_back(host); }   // those with rules of their own need exceptions the engine's lists already have
    for (auto& [host, who] : j[L"domains"].fields) if (!r.owner.count(host)) { auto& e = j[L"entities"][who.text]; r.owner[host] = e[L"displayName"].text.empty() ? who.text : e[L"displayName"].text; }
    out = std::move(r); return true;
}
std::wstring companyOf(const Radar& r, const std::wstring& host) {
    for (auto k = host; !k.empty();) { if (auto i = r.owner.find(k); i != r.owner.end()) return i->second; size_t d = k.find(L'.'); if (d == std::wstring::npos) break; k = k.substr(d + 1); }
    auto k = host; for (size_t d = k.find(L'.'); d != std::wstring::npos && sameOwner(L"https://" + k.substr(d + 1), L"https://" + host); d = k.find(L'.')) k = k.substr(d + 1); return k;
}

static std::wstring array(const std::vector<std::wstring>& v) { std::wstring o = L"["; for (auto& x : v) o += (o.size() > 1 ? L"," : L"") + jsonQuote(x); return o + L"]"; }
std::wstring engineModes(const ShieldState& s) {
    std::vector<std::wstring> by[4]; auto put = [&](const std::wstring& h, Guard l) { by[l == Guard::Off ? 0 : l == Guard::Light ? 1 : 3].push_back(h); }; put(L"all-urls", s.start); for (auto& [h, l] : s.sites) put(h, l);
    return L"{\"none\":" + array(by[0]) + L",\"basic\":" + array(by[1]) + L",\"optimal\":[],\"complete\":" + array(by[3]) + L"}";
}
std::wstring engineRulesets(const ShieldState& s) {
    std::vector<std::wstring> v; auto add = [&](bool on, std::initializer_list<const wchar_t*> n) { if (on) for (auto x : n) v.push_back(x); };
    add(s.ads, { L"ublock-filters", L"easylist", L"pgl" }); add(s.trackers, { L"easyprivacy" }); add(s.malware, { L"ublock-badware", L"urlhaus-full" }); add(s.nag, { L"annoyances-overlays" }); add(s.cookies, { L"annoyances-cookies" }); add(s.social, { L"annoyances-social", L"annoyances-widgets" });
    for (auto& r : s.regions) v.push_back(r); for (auto& l : s.lists) v.push_back(l); return array(v);
}
// Only parameters that carry who you are or where you came from, and that no page needs to work.
static const wchar_t* const kTracking[] = { L"utm_source", L"utm_medium", L"utm_campaign", L"utm_term", L"utm_content", L"utm_id", L"utm_name", L"utm_reader", L"utm_social", L"utm_brand", L"utm_source_platform", L"utm_creative_format", L"utm_marketing_tactic", L"fbclid", L"gclid", L"gclsrc", L"dclid", L"gbraid", L"wbraid", L"gad_source", L"gad_campaignid", L"srsltid",
    L"msclkid", L"yclid", L"twclid", L"ttclid", L"li_fat_id", L"epik", L"igshid", L"igsh", L"mc_cid", L"mc_eid", L"mkt_tok", L"_hsenc", L"_hsmi", L"__hssc", L"__hstc", L"__hsfp", L"hsCtaTracking", L"vero_id", L"vero_conv", L"oly_anon_id", L"oly_enc_id", L"_openstat", L"ml_subscriber", L"ml_subscriber_hash", L"ref_src", L"_branch_match_id", L"_branch_referrer", L"mtm_source", L"mtm_medium", L"mtm_campaign", L"mtm_keyword", L"mtm_content" };
std::wstring engineRules(const ShieldState& s, const Radar& r) {
    std::vector<std::wstring> rules; int id = kFirstRule; std::vector<std::wstring> in, out; for (auto& [h, l] : s.sites) (l == Guard::Aggressive ? in : out).push_back(h); bool all = s.start == Guard::Aggressive, some = all || !in.empty();
    auto where = [&](const wchar_t* key, std::vector<std::wstring> also = {}) {   // `key` is Requested or Initiator, as in requestDomains
        std::wstring o; if (!all) { o += L",\"" + std::wstring(key) + L"Domains\":" + array(in); } auto no = all || !also.empty() ? out : std::vector<std::wstring>{}; no.insert(no.end(), also.begin(), also.end()); std::wstring k = key; k[0] = (wchar_t)towupper(k[0]); if (!no.empty()) o += L",\"excluded" + k + L"Domains\":" + array(no); return o; };
    auto rule = [&](int priority, const std::wstring& action, const std::wstring& condition) { if (id < kLastRule) rules.push_back(L"{\"id\":" + std::to_wstring(id++) + L",\"priority\":" + std::to_wstring(priority) + L",\"action\":" + action + L",\"condition\":{" + condition + L"}}"); };
    if (some && s.links) { std::wstring p; for (auto k : kTracking) p += (p.empty() ? L"" : L",") + jsonQuote(k); rule(10, L"{\"type\":\"redirect\",\"redirect\":{\"transform\":{\"queryTransform\":{\"removeParams\":[" + p + L"]}}}}", L"\"resourceTypes\":[\"main_frame\"],\"requestMethods\":[\"get\"]" + where(L"request")); }
    if (some && s.radar) for (auto& [who, hosts] : r.block) { auto own = r.sites.find(who); rule(1, L"{\"type\":\"block\"}", L"\"requestDomains\":" + array(hosts) + L",\"domainType\":\"thirdParty\"" + where(L"initiator", own == r.sites.end() ? std::vector<std::wstring>{} : own->second)); }
    std::set<std::wstring> ads; for (auto& l : s.learned) if (!l.ad.empty()) ads.insert(l.ad); if (!ads.empty()) rule(20, L"{\"type\":\"block\"}", L"\"requestDomains\":" + array({ ads.begin(), ads.end() }) + L",\"resourceTypes\":[\"main_frame\",\"sub_frame\",\"script\",\"image\",\"xmlhttprequest\",\"ping\",\"other\"]");
    std::wstring o = L"["; for (auto& x : rules) o += (o.size() > 1 ? L"," : L"") + x; return o + L"]";
}
bool trustedWindow(const std::wstring& url) {
    static const wchar_t* const ok[] = { L"google.com", L"microsoftonline.com", L"live.com", L"microsoft.com", L"apple.com", L"facebook.com", L"github.com", L"gitlab.com", L"discord.com", L"twitter.com", L"x.com", L"linkedin.com", L"amazon.com", L"yahoo.com", L"okta.com", L"auth0.com", L"steamcommunity.com", L"steampowered.com", L"twitch.tv", L"spotify.com", L"reddit.com", L"tiktok.com",
        L"paypal.com", L"stripe.com", L"klarna.com", L"adyen.com", L"checkout.com", L"braintreegateway.com", L"shopify.com", L"gcash.com", L"maya.ph", L"paymongo.com", L"xendit.co", L"dragonpay.ph" };
    for (auto h : ok) if (sameSite(std::wstring(L"https://") + h, url)) return true; return url.empty() || startsWith(url, L"about:") || startsWith(url, L"blob:");
}
