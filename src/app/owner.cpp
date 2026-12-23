#include "app/owner.h"
#include <roapi.h>
#include <userconsentverifierinterop.h>
#include <windows.security.credentials.ui.h>
#include <wincred.h>
#include <wrl.h>
#include <wrl/wrappers/corewrappers.h>
using Microsoft::WRL::Callback; using Microsoft::WRL::ComPtr;
namespace Ui = ABI::Windows::Security::Credentials::UI; namespace Wf = ABI::Windows::Foundation;

// For a PC without a PIN, fingerprint or face: the Windows password.
static bool windowsPassword(HWND h, const std::wstring& why) {
    CREDUI_INFOW i{ sizeof i, h, why.c_str(), L"Is it you?", nullptr }; ULONG pack = 0, size = 0; void* out = nullptr; BOOL keep = FALSE; if (CredUIPromptForWindowsCredentialsW(&i, 0, &pack, nullptr, 0, &out, &size, &keep, CREDUIWIN_ENUMERATE_CURRENT_USER) != ERROR_SUCCESS) return false;
    wchar_t u[514], d[256], p[514]; DWORD a = 514, b = 256, c = 514; bool ok = false; if (CredUnPackAuthenticationBufferW(CRED_PACK_PROTECTED_CREDENTIALS, out, size, u, &a, d, &b, p, &c)) { std::wstring user = u, dom = d; if (size_t k = user.find(L'\\'); k != std::wstring::npos) { dom = user.substr(0, k); user = user.substr(k + 1); }
        HANDLE t = nullptr; ok = LogonUserW(user.c_str(), dom.empty() ? L"." : dom.c_str(), p, LOGON32_LOGON_INTERACTIVE, LOGON32_PROVIDER_DEFAULT, &t) != 0; if (t) { BYTE x[256], y[256]; DWORD n; HANDLE me = nullptr; ok = ok && OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &me) && GetTokenInformation(t, TokenUser, x, 256, &n) && GetTokenInformation(me, TokenUser, y, 256, &n) && EqualSid(((TOKEN_USER*)x)->User.Sid, ((TOKEN_USER*)y)->User.Sid); if (me) CloseHandle(me); CloseHandle(t); } }
    SecureZeroMemory(p, sizeof p); SecureZeroMemory(out, size); CoTaskMemFree(out); return ok;
}
void askOwner(HWND h, HWND to, UINT message, const std::wstring& why, std::function<void(bool)> done) {
#ifdef PEEK_TESTING
    (void)h; (void)to; (void)message; (void)why; if (!GetEnvironmentVariableW(L"PEEK_TEST_NOBODY", nullptr, 0)) done(true);   // with it, nobody ever answers
#else
    using Op = Wf::IAsyncOperation<Ui::UserConsentVerificationResult>; using Done = Wf::IAsyncOperationCompletedHandler<Ui::UserConsentVerificationResult>;
    ComPtr<IUserConsentVerifierInterop> v; ComPtr<Op> op; Microsoft::WRL::Wrappers::HStringReference name(RuntimeClass_Windows_Security_Credentials_UI_UserConsentVerifier); Microsoft::WRL::Wrappers::HString text; text.Set(why.c_str(), (unsigned)why.size());
    if (FAILED(RoGetActivationFactory(name.Get(), IID_PPV_ARGS(&v))) || FAILED(v->RequestVerificationForWindowAsync(h, text.Get(), IID_PPV_ARGS(&op)))) { done(windowsPassword(h, why)); return; }
    op->put_Completed(Callback<Done>([h, why, done, to, message](Op* o, AsyncStatus st) {
        Ui::UserConsentVerificationResult r = Ui::UserConsentVerificationResult_Canceled; if (st == AsyncStatus::Completed) o->GetResults(&r);
        int how = r == Ui::UserConsentVerificationResult_Verified ? 1 : r == Ui::UserConsentVerificationResult_DeviceNotPresent || r == Ui::UserConsentVerificationResult_NotConfiguredForUser || r == Ui::UserConsentVerificationResult_DisabledByPolicy ? 2 : 0;
        auto* go = new std::function<void()>([h, why, done, how] { done(how == 1 || (how == 2 && windowsPassword(h, why))); }); if (!PostMessageW(to, message, 0, (LPARAM)go)) delete go; return S_OK; }).Get());
#endif
}
