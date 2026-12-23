// Optional update check & in-app installer updater via GitHub Releases.
#include "App.h"
#include "I18n.h"
#include "Platform.h"
#include "UpdateCheck.h"
#include "Version.h"

#include <windows.h>
#include <shellapi.h>
#include <imgui.h>

#include <atomic>
#include <cfloat>
#include <cstdio>
#include <ctime>
#include <thread>

struct App::UpdateCheckState {
    std::atomic<bool> done{ false };
    bool ok = false;
    bool manual = false;
    UpdateInfo info;
};

struct App::UpdateDownloadState {
    std::atomic<bool> done{ false };
    std::atomic<bool> cancel{ false };
    std::atomic<uint64_t> received{ 0 };
    std::atomic<uint64_t> total{ 0 };
    bool ok = false;
    std::string err;
    std::wstring destPath;
};

void App::startUpdateCheck(bool manual)
{
    if (m_updateCheck && !m_updateCheck->done) return;   // already running
    auto st = std::make_shared<UpdateCheckState>();
    st->manual = manual;
    m_updateCheck = st;
    std::thread([st, hwnd = m_hwnd] {
        if (!st->manual) Sleep(3000);   // keep startup I/O free for the first frames
        st->ok = FetchUpdateInfo(st->info);
        st->done = true;
        PostMessageW(hwnd, WM_NULL, 0, 0);
    }).detach();
}

void App::startUpdateDownload()
{
    if (m_updateDownload && !m_updateDownload->done) return;
    if (m_updateDownloadUrl.empty()) {
        OpenUrl(m_updateUrl.empty() ? APP_PRODUCT_URL_W : FromUtf8(m_updateUrl).c_str());
        m_updateVersion.clear();
        return;
    }

    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    const std::wstring dest = std::wstring(tmp) + L"LumenSequence-" + FromUtf8(m_updateVersion) + L"-Setup.exe";
    const std::wstring url = FromUtf8(m_updateDownloadUrl);

    auto dl = std::make_shared<UpdateDownloadState>();
    dl->destPath = dest;
    m_updateDownload = dl;
    std::thread([dl, url, hwnd = m_hwnd] {
        std::string err;
        const bool ok = HttpDownload(url, dl->destPath, [&](uint64_t rec, uint64_t tot) {
            dl->received = rec;
            dl->total = tot;
            PostMessageW(hwnd, WM_NULL, 0, 0);
            return !dl->cancel.load();
        }, err);
        if (ok && dl->received.load() < (1ull << 20)) {
            dl->ok = false;
            dl->err = "Downloaded installer appears incomplete.";
            DeleteFileW(dl->destPath.c_str());
        } else {
            dl->ok = ok;
            dl->err = err;
        }
        dl->done = true;
        PostMessageW(hwnd, WM_NULL, 0, 0);
    }).detach();
}

void App::pollUpdateCheck()
{
    if (m_updateDownload && m_updateDownload->done) {
        const auto dl = std::move(m_updateDownload);
        m_updateDownload.reset();
        if (dl->cancel) {
            showToast("Update download cancelled.");
        } else if (dl->ok) {
            const intptr_t rc = (intptr_t)ShellExecuteW(
                m_hwnd, L"open", dl->destPath.c_str(), L"/UPDATE /S /R", nullptr, SW_SHOWNORMAL);
            if (rc > 32) {
                m_updateVersion.clear();
                PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
                return;
            }
            showToast("Failed to launch update installer.", true);
        } else {
            showToast("Update download failed: " + dl->err, true);
        }
        m_renderFrames = 3;
    }

    if (!m_updateCheck || !m_updateCheck->done) return;
    const auto st = std::move(m_updateCheck);
    m_updateCheck.reset();
    if (!st->ok) {
        if (st->manual) showToast(tr(S::UpdateFailed), true);
        return;
    }
    m_settings.lastUpdateCheck = (long long)std::time(nullptr);
    const UpdateInfo& u = st->info;
    const bool newer = CompareVersions(u.version, APP_VERSION) > 0;
    if (newer && (st->manual || u.version != m_settings.skipVersion)) {
        m_updateVersion = u.version;
        m_updateUrl = u.url;
        m_updateDownloadUrl = u.downloadUrl;
        m_updateNotes = GetLanguage() == Lang::Italian && !u.notesIt.empty() ? u.notesIt : u.notesEn;
    } else if (st->manual) {
        if (newer) {
            m_updateVersion = u.version;
            m_updateUrl = u.url;
            m_updateDownloadUrl = u.downloadUrl;
        } else {
            showToast(tr(S::UpToDate));
        }
    }
    m_renderFrames = 3;
}

void App::drawUpdateBanner()
{
    if (m_updateVersion.empty() && !m_updateDownload) return;
    const float s = m_dpiScale;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float w = 400 * s, margin = 14 * s;
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x - m_panelW - margin, vp->Pos.y + vp->Size.y - m_bottomBarH - margin),
                            ImGuiCond_Always, ImVec2(1, 1));
    ImGui::SetNextWindowSize(ImVec2(w, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16 * s, 12 * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10 * s);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.11f, 0.125f, 0.165f, 0.97f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.29f, 0.56f, 1.0f, 0.6f));
    ImGui::Begin("##update", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                          ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::Text("%s: %s %s", tr(S::UpdateAvailable), APP_NAME, m_updateVersion.c_str());
    ImGui::TextDisabled("%s %s", tr(S::InstalledVersion), APP_VERSION);
    if (!m_updateNotes.empty()) {
        ImGui::Spacing();
        ImGui::PushTextWrapPos(w - 16 * s);
        ImGui::TextUnformatted(m_updateNotes.c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::Spacing();

    if (m_updateDownload) {
        const uint64_t rec = m_updateDownload->received.load();
        const uint64_t tot = m_updateDownload->total.load();
        const float frac = tot > 0 ? float(double(rec) / double(tot)) : 0.0f;
        char prog[64];
        if (tot > 0)
            snprintf(prog, sizeof(prog), "%.1f / %.1f MB", rec / 1048576.0, tot / 1048576.0);
        else
            snprintf(prog, sizeof(prog), "%.1f MB", rec / 1048576.0);
        ImGui::ProgressBar(frac, ImVec2(-FLT_MIN, 0), prog);
        ImGui::Spacing();
        if (ImGui::Button(tr(S::Cancel))) m_updateDownload->cancel = true;
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.29f, 0.56f, 1.0f, 0.78f));
        const char* btnLbl = m_updateDownloadUrl.empty() ? tr(S::Download) : "Update Now";
        if (ImGui::Button(btnLbl)) {
            if (!m_updateDownloadUrl.empty() && !IsPortable()) {
                startUpdateDownload();
            } else {
                OpenUrl(m_updateUrl.empty() ? APP_PRODUCT_URL_W : FromUtf8(m_updateUrl).c_str());
                m_updateVersion.clear();
            }
        }
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (ImGui::Button(tr(S::Later))) m_updateVersion.clear();
        ImGui::SameLine();
        if (ImGui::Button(tr(S::SkipVersion))) {
            m_settings.skipVersion = m_updateVersion;
            m_updateVersion.clear();
        }
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.65f, 0.25f, 0.20f));
        if (ImGui::Button("Tip")) OpenUrl(APP_SUPPORT_URL_W);
        ImGui::PopStyleColor();
        ImGui::SetItemTooltip("Support mouant8 on Ko-fi");
    }

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);
}

void App::drawUpdateSettings()
{
    ImGui::Spacing();
    ImGui::SeparatorText(tr(S::Updates));
    ImGui::Checkbox(tr(S::CheckUpdates), &m_settings.checkUpdates);
    ImGui::SameLine();
    const bool running = (m_updateCheck != nullptr) || (m_updateDownload != nullptr);
    ImGui::BeginDisabled(running);
    if (ImGui::SmallButton(running ? "..." : tr(S::CheckNow))) startUpdateCheck(true);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.65f, 0.25f, 0.22f));
    if (ImGui::SmallButton("Tip on Ko-fi")) OpenUrl(APP_SUPPORT_URL_W);
    ImGui::PopStyleColor();
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s", tr(S::UpdatePrivacy));
    if (IsPortable()) ImGui::TextDisabled("%s %s", tr(S::PortableMode), ToUtf8(GetAppDataDir()).c_str());
    ImGui::PopTextWrapPos();
}
