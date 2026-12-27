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
    on(L"links", s.links); on(L"scam", s.scam); on(L"cookies", s.cookies); on(L"social", s.social); on(L"traps", s.traps); on(L"stay", s.stay); on(L"nag", s.nag); on(L"ads", s.ads); on(L"trackers", s.trackers); on(L"radar", s.radar); on(L"malware", s.malware); on(L"moved", s.moved); on(L"notice", s.notice); on(L"intro", s.intro); on(L"strict", s.strict); on(L"gpc", s.gpc); on(L"hide", s.hide); if (j[L"twin"].number == 2) s.twin = 2;
    for (auto& v : j[L"regions"].items) s.regions.push_back(v.text); for (auto& v : j[L"lists"].items) if (startsWith(v.text, L"https://")) s.lists.push_back(v.text);
    for (auto& v : j[L"learned"].items) { Lesson l{ v[L"kind"].text, v[L"site"].text, v[L"ad"].text, (int)v[L"stopped"].number, v[L"everywhere"].flag, v[L"data"].text }; if (!l.kind.empty() && (l.ad.empty() || hostLike(l.ad))) s.learned.push_back(l); }
    s.fixes = readFixes(j[L"fixes"]); return s;
}
std::string writeShield(const ShieldState& s) {
    auto yes = [](bool b) { return std::wstring(b ? L"true" : L"false"); }; auto list = [](const std::vector<std::wstring>& v) { std::wstring o = L"["; for (auto& x : v) o += (o.size() > 1 ? L"," : L"") + jsonQuote(x); return o + L"]"; };
    std::wstring o = L"{\"start\":" + jsonQuote(levelName(s.start)) + L",\"sites\":{"; bool first = true; for (auto& [h, l] : s.sites) { o += (first ? L"" : L",") + jsonQuote(h) + L":" + jsonQuote(levelName(l)); first = false; }
    o += L"},\"links\":" + yes(s.links) + L",\"scam\":" + yes(s.scam) + L",\"cookies\":" + yes(s.cookies) + L",\"social\":" + yes(s.social) + L",\"traps\":" + yes(s.traps) + L",\"stay\":" + yes(s.stay) + L",\"nag\":" + yes(s.nag) + L",\"ads\":" + yes(s.ads) + L",\"trackers\":" + yes(s.trackers) + L",\"radar\":" + yes(s.radar) + L",\"malware\":" + yes(s.malware) + L",\"moved\":" + yes(s.moved) + L",\"notice\":" + yes(s.notice) + L",\"intro\":" + yes(s.intro) + L",\"strict\":" + yes(s.strict) + L",\"gpc\":" + yes(s.gpc) + L",\"hide\":" + yes(s.hide) + L",\"twin\":" + std::to_wstring(s.twin);
    o += L",\"regions\":" + list(s.regions) + L",\"lists\":" + list(s.lists) + L",\"learned\":["; first = true;
    for (auto& l : s.learned) { o += (first ? L"" : L",") + std::wstring(L"{\"kind\":") + jsonQuote(l.kind) + L",\"site\":" + jsonQuote(l.site) + L",\"ad\":" + jsonQuote(l.ad) + L",\"stopped\":" + std::to_wstring(l.stopped) + L",\"everywhere\":" + yes(l.everywhere) + (l.data.empty() ? L"" : L",\"data\":" + jsonQuote(l.data)) + L"}"; first = false; }
    return toUtf8(o + L"],\"fixes\":" + writeFixes(s.fixes) + L"}");
}
Guard levelFor(const ShieldState& s, const std::wstring& url, std::wstring* by) {
    if (by) by->clear(); auto h = shieldHost(url); if (h.empty()) return Guard::Off;
    for (auto k = h; !k.empty();) { if (auto i = s.sites.find(k); i != s.sites.end()) { if (by) *by = k; return i->second; } size_t d = k.find(L'.'); if (d == std::wstring::npos) break; k = k.substr(d + 1); }
    return s.start;
}
void setLevel(ShieldState& s, const std::wstring& host, Guard l) { if (!hostLike(host)) return; s.sites.erase(host); if (levelFor(s, L"https://" + host) != l) s.sites[host] = l; }
bool blocksAd(const Lesson& l) { return !l.ad.empty() && l.kind != L"fine"; }   // "fine" names a site the user wants to reach
void learn(ShieldState& s, const Lesson& l) { for (auto& o : s.learned) if (o.kind == l.kind && o.site == l.site && o.ad == l.ad) { o.everywhere = l.everywhere; o.data = l.data; return; } s.learned.push_back(l); }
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

std::wstring startedState(const Json& was, const Json& now) {
    static const wchar_t* const no[] = { L"token", L"auth", L"session", L"jwt", L"csrf", L"xsrf", L"passw", L"secret", L"user", L"email" }; static const wchar_t* const counters[] = { L"_ga", L"_gid", L"_gat", L"_gcl", L"_fbp", L"_fbc", L"__gads", L"__gpi", L"__eoi", L"_ym", L"amplitude", L"_hj", L"_cl", L"ajs_", L"mp_", L"__utm", L"_pk_", L"optimizely" };
    auto good = [&](const std::wstring& k, const std::wstring& v) { auto n = lower(k); if (n.empty() || n.size() > 80 || v.size() > 120) return false; for (auto x : no) if (n.find(x) != std::wstring::npos) return false; for (auto x : counters) if (startsWith(n, x)) return false; return true; };
    auto cookies = [](const std::wstring& all) { std::map<std::wstring, std::wstring> o; for (auto& c : split(all, L';')) { auto t = trim(c); size_t e = t.find(L'='); if (e != std::wstring::npos) o[t.substr(0, e)] = t.substr(e + 1); } return o; };
    std::map<std::wstring, std::wstring> s[4]; int n = 0; auto put = [&](int i, const std::wstring& k, const std::wstring& v) { if (n < 12 && good(k, v)) { s[i][k] = v; n++; } };
    int at = 0; for (auto k : { L"s", L"l" }) { for (auto& [name, v] : now[k].fields) if (was[k].fields.empty() || was[k][name].kind != Json::String || was[k][name].text != v.text) put(at, name, v.text); at++; }
    auto c0 = cookies(was[L"c"].text), c1 = cookies(now[L"c"].text); for (auto& [k, v] : c1) if (auto i = c0.find(k); (i == c0.end() || i->second != v) && v.find_first_of(L"\r\n") == std::wstring::npos) put(2, k, v);
    auto cut = [](const std::wstring& u, std::wstring& path, std::map<std::wstring, std::wstring>& q, std::wstring& hash) { size_t h = u.find(L'#'); if (h != std::wstring::npos) hash = u.substr(h + 1); auto t = u.substr(0, h); size_t m = t.find(L'?'); if (m != std::wstring::npos) for (auto& p : split(t.substr(m + 1), L'&')) if (!p.empty()) { size_t e = p.find(L'='); q[p.substr(0, e)] = e == std::wstring::npos ? L"" : p.substr(e + 1); } t = t.substr(0, m); size_t a = t.find(L"://"); a = a == std::wstring::npos ? a : t.find(L'/', a + 3); path = a == std::wstring::npos ? L"/" : t.substr(a); };
    std::wstring p0, p1, h0, h1; std::map<std::wstring, std::wstring> q0, q1; cut(was[L"u"].text, p0, q0, h0); cut(now[L"u"].text, p1, q1, h1); bool place = p0 == p1; if (place) for (auto& [k, v] : q1) if (!q0.count(k) && k.find(L'%') == std::wstring::npos && v.find(L'%') == std::wstring::npos) put(3, k, v); auto hash = place && h0 != h1 && good(L"x", h1) ? h1 : L""; if (!n && hash.empty()) return L"";
    std::wstring o = L"{"; static const wchar_t* const name[] = { L"s", L"l", L"c", L"q" }; for (int i = 0; i < 4; i++) { o += (i ? L",\"" : L"\"") + std::wstring(name[i]) + L"\":{"; bool first = true; for (auto& [k, v] : s[i]) { o += (first ? L"" : L",") + jsonQuote(k) + L":" + jsonQuote(v); first = false; } o += L"}"; }
    return o + L",\"p\":" + jsonQuote(p0) + L",\"h\":" + jsonQuote(hash) + L"}";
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
    std::vector<std::wstring> on, off; for (auto& [h, l] : s.sites) (l >= Guard::Strong ? on : off).push_back(h); const bool most = s.start >= Guard::Strong;
    auto strong = [&] { return (most ? std::wstring() : L",\"requestDomains\":" + array(on)) + (most && !off.empty() ? L",\"excludedRequestDomains\":" + array(off) : L""); };
    if (s.gpc) { std::vector<std::wstring> none, any; for (auto& [h, l] : s.sites) (l == Guard::Off ? none : any).push_back(h); if (s.start != Guard::Off || !any.empty()) rule(5, L"{\"type\":\"modifyHeaders\",\"requestHeaders\":[{\"header\":\"Sec-GPC\",\"operation\":\"set\",\"value\":\"1\"}]}", L"\"resourceTypes\":[\"main_frame\",\"sub_frame\",\"script\",\"image\",\"xmlhttprequest\",\"ping\",\"other\"]" + (s.start == Guard::Off ? L",\"requestDomains\":" + array(any) : none.empty() ? L"" : L",\"excludedRequestDomains\":" + array(none))); }
    if ((most || !on.empty()) && s.links) { std::wstring p; for (auto k : kTracking) p += (p.empty() ? L"" : L",") + jsonQuote(k); rule(10, L"{\"type\":\"redirect\",\"redirect\":{\"transform\":{\"queryTransform\":{\"removeParams\":[" + p + L"]}}}}", L"\"resourceTypes\":[\"main_frame\"],\"requestMethods\":[\"get\"]" + strong()); }
    if (some && s.radar) for (auto& [who, hosts] : r.block) { auto own = r.sites.find(who); rule(1, L"{\"type\":\"block\"}", L"\"requestDomains\":" + array(hosts) + L",\"domainType\":\"thirdParty\"" + where(L"initiator", own == r.sites.end() ? std::vector<std::wstring>{} : own->second)); }
    std::set<std::wstring> ads; for (auto& l : s.learned) if (blocksAd(l)) ads.insert(l.ad); if (!ads.empty()) rule(20, L"{\"type\":\"block\"}", L"\"requestDomains\":" + array({ ads.begin(), ads.end() }) + L",\"resourceTypes\":[\"main_frame\",\"sub_frame\",\"script\",\"image\",\"xmlhttprequest\",\"ping\",\"other\"]");
    for (auto& x : fixRules(s.fixes)) if (id < kLastRule) rules.push_back(L"{\"id\":" + std::to_wstring(id++) + L"," + x + L"}");
    std::wstring o = L"["; for (auto& x : rules) o += (o.size() > 1 ? L"," : L"") + x; return o + L"]";
}
bool trustedWindow(const std::wstring& url) {
    static const wchar_t* const ok[] = { L"google.com", L"microsoftonline.com", L"live.com", L"microsoft.com", L"apple.com", L"facebook.com", L"github.com", L"gitlab.com", L"discord.com", L"twitter.com", L"x.com", L"linkedin.com", L"amazon.com", L"yahoo.com", L"okta.com", L"auth0.com", L"steamcommunity.com", L"steampowered.com", L"twitch.tv", L"spotify.com", L"reddit.com", L"tiktok.com", L"line.me", L"kakao.com", L"naver.com", L"qq.com",
        L"paypal.com", L"stripe.com", L"klarna.com", L"adyen.com", L"checkout.com", L"braintreegateway.com", L"shopify.com", L"squareup.com", L"worldpay.com", L"authorize.net", L"paddle.com", L"2checkout.com", L"affirm.com", L"afterpay.com", L"wise.com", L"payoneer.com", L"revolut.com",
        L"mollie.com", L"ideal.nl", L"przelewy24.pl", L"swish.nu", L"vipps.no", L"iyzipay.com", L"mercadopago.com", L"mercadopago.com.br", L"payu.com", L"razorpay.com", L"paytm.in", L"paytm.com", L"phonepe.com", L"alipay.com", L"tenpay.com", L"paypay.ne.jp", L"kakaopay.com", L"tosspayments.com", L"omise.co", L"midtrans.com", L"xendit.co", L"billplz.com", L"momo.vn",
        L"vnpayment.vn", L"gcash.com", L"maya.ph", L"paymongo.com", L"dragonpay.ph", L"paystack.com", L"flutterwave.com", L"payfast.co.za", L"paytabs.com", L"tap.company", L"cardinalcommerce.com" };
    for (auto h : ok) if (sameSite(std::wstring(L"https://") + h, url)) return true; return url.empty() || startsWith(url, L"about:") || startsWith(url, L"blob:");
}
ClickOn clickOn(const std::wstring& w) { return w == L"link" ? ClickOn::Link : w == L"named" || w == L"key" ? ClickOn::Named : w == L"bare" ? ClickOn::Bare : w == L"frame" ? ClickOn::Frame : ClickOn::Nothing; }
bool strays(ClickOn on, const std::wstring& link, const std::wstring& page, const std::wstring& goal, bool user, unsigned long long ms, bool tricked) {
    if (!startsWith(page, L"http") || !startsWith(goal, L"http") || sameOwner(page, goal) || trustedWindow(goal)) return false;
    const bool now = ms < 4000 || (on == ClickOn::Frame && user);   // inside an embedded page only the first click is seen
    if (!now || on == ClickOn::Nothing) return tricked;
    if (on == ClickOn::Link) return !sameOwner(link, goal) && !sameOwner(link, page);   // a site's own link may lead out through its own redirect
    return on == ClickOn::Named ? tricked : true;
}
