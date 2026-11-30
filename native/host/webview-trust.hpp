#pragma once
#include "bridge-policy.hpp"

namespace trusted_webview {
using bridge_security::Page;
bridge_security::Ledger ledger;
bool mainDocument = false, settingsDocument = false;
ICoreWebView2 *target(Page page) { return page == Page::Main ? web : settingsWeb; }
bool &documentReady(Page page) {
  return page == Page::Main ? mainDocument : settingsDocument;
}
void invalidate(Page page) {
  documentReady(page) = false;
  ledger.invalidate(page);
}
bool current(Page page) {
  auto w = target(page);
  if (!w || !documentReady(page)) return false;
  LPWSTR uri = nullptr;
  auto hr = w->get_Source(&uri);
  bool ok = SUCCEEDED(hr) && uri && bridge_security::allowed(page, uri);
  CoTaskMemFree(uri);
  return ok;
}
void send(Page page, const json &value) {
  if (!current(page)) return;
  auto text = wide(value.dump());
  target(page)->PostWebMessageAsJson(text.c_str());
}
void post(const json &value) {
  if (value.value("kind", std::string()) == "reply") {
    if (!value.contains("id") || !value["id"].is_string()) return;
    auto route = ledger.take(value["id"].get<std::string>());
    if (!route) return; // Cancelled document / no matching trusted request.
    auto reply = value;
    reply["id"] = route->originalId;
    send(route->page, reply);
  } else {
    send(Page::Main, value);
    send(Page::Settings, value);
  }
}
void receive(Page page, ICoreWebView2WebMessageReceivedEventArgs *args) {
  LPWSTR source = nullptr, body = nullptr;
  auto hr = args->get_Source(&source);
  bool ok = SUCCEEDED(hr) && source && bridge_security::allowed(page, source)
            && current(page);
  CoTaskMemFree(source);
  if (!ok) { log("bridge-source-rejected"); return; }
  hr = args->TryGetWebMessageAsString(&body);
  if (FAILED(hr) || !body) { CoTaskMemFree(body); return; }
  auto text = utf8(body);
  CoTaskMemFree(body);
  try {
    auto value = json::parse(text);
    auto kind = value.value("kind", std::string());
    if (kind == "rpc") {
      if (!value.contains("id") || !value["id"].is_string()) return;
      value["id"] = ledger.issue(page, value["id"].get<std::string>());
    } else if (kind != "notify") return;
    message(value.dump());
  } catch (const std::exception &) { log("bridge-message-rejected"); }
}
bool install(ICoreWebView2 *w, Page page) {
  invalidate(page);
  auto navigation = new Handler<ICoreWebView2NavigationStartingEventHandler,
      ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *>(
      [page](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *a) {
        LPWSTR uri = nullptr;
        auto hr = a->get_Uri(&uri);
        bool ok = SUCCEEDED(hr) && uri && bridge_security::allowed(page, uri);
        CoTaskMemFree(uri);
        if (!ok) { a->put_Cancel(TRUE); log("navigation-rejected"); }
        else invalidate(page);
        return S_OK;
      });
  auto content = new Handler<ICoreWebView2ContentLoadingEventHandler,
      ICoreWebView2 *, ICoreWebView2ContentLoadingEventArgs *>(
      [page](ICoreWebView2 *sender, ICoreWebView2ContentLoadingEventArgs *) {
        LPWSTR uri = nullptr;
        auto hr = sender->get_Source(&uri);
        documentReady(page) = SUCCEEDED(hr) && uri && bridge_security::allowed(page, uri);
        CoTaskMemFree(uri);
        return S_OK;
      });
  auto frame = new Handler<ICoreWebView2NavigationStartingEventHandler,
      ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *>(
      [](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *a) {
        a->put_Cancel(TRUE); log("frame-navigation-rejected"); return S_OK;
      });
  auto window = new Handler<ICoreWebView2NewWindowRequestedEventHandler,
      ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *>(
      [](ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *a) {
        a->put_Handled(TRUE); log("new-window-rejected"); return S_OK;
      });
  auto receiveHandler = new Handler<ICoreWebView2WebMessageReceivedEventHandler,
      ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *>(
      [page](ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *a) {
        receive(page, a); return S_OK;
      });
  // Navigation cancellation alone need not suppress every provisional request.
  // Block untrusted document loads as well, without affecting audio/VMD fetches.
  auto resource = new Handler<ICoreWebView2WebResourceRequestedEventHandler,
      ICoreWebView2 *, ICoreWebView2WebResourceRequestedEventArgs *>(
      [page](ICoreWebView2 *, ICoreWebView2WebResourceRequestedEventArgs *a) {
        // Filters are shared by every handler on this WebView. The existing
        // VMD filter also raises this event; never block its non-document fetch.
        COREWEBVIEW2_WEB_RESOURCE_CONTEXT context;
        if (FAILED(a->get_ResourceContext(&context)) ||
            context != COREWEBVIEW2_WEB_RESOURCE_CONTEXT_DOCUMENT) return S_OK;
        ICoreWebView2WebResourceRequest *request = nullptr;
        LPWSTR uri = nullptr;
        auto hr = a->get_Request(&request);
        bool ok = SUCCEEDED(hr) && request && SUCCEEDED(request->get_Uri(&uri))
                  && uri && bridge_security::allowed(page, uri);
        CoTaskMemFree(uri);
        if (request) request->Release();
        if (!ok) {
          ICoreWebView2WebResourceResponse *response = nullptr;
          if (SUCCEEDED(environment->CreateWebResourceResponse(nullptr, 403,
                  L"Blocked", L"Content-Type: text/plain", &response))) {
            a->put_Response(response); response->Release();
          }
          log("document-resource-rejected");
        }
        return S_OK;
      });
  EventRegistrationToken a{}, b{}, c{}, d{}, e{};
  auto hn = w->add_NavigationStarting(navigation, &a);
  auto hc = w->add_ContentLoading(content, &b);
  auto hf = w->add_FrameNavigationStarting(frame, &c);
  auto hw = w->add_NewWindowRequested(window, &d);
  auto hm = w->add_WebMessageReceived(receiveHandler, &e);
  EventRegistrationToken f{};
  auto hfilter = w->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_DOCUMENT);
  auto hr = w->add_WebResourceRequested(resource, &f);
  navigation->Release(); content->Release(); frame->Release();
  window->Release(); receiveHandler->Release(); resource->Release();
  return SUCCEEDED(hn) && SUCCEEDED(hc) && SUCCEEDED(hf) && SUCCEEDED(hw) && SUCCEEDED(hm)
         && SUCCEEDED(hfilter) && SUCCEEDED(hr);
}
}
