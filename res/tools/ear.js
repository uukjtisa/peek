// The panel can't talk to Peek itself, and this page can: it is open out of sight for as long as the developer tools are.
chrome.runtime.onMessage.addListener((m,_,answer)=>{chrome.webview.postMessage('tools?'+new URLSearchParams(m));answer(1)});
