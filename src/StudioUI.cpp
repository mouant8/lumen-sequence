// Lumen Sequence — Dual-Mode Workspace (Clean floating glassmorphic UI & Studio docked Nuke/Resolve UI)
// and Non-Destructive Frame Annotation Bar.
#include "App.h"
#include "I18n.h"
#include "Platform.h"
#include "Version.h"

#include <windows.h>
#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

double NowSec()
{
    static LARGE_INTEGER freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) / double(freq.QuadPart);
}

std::string FpsText(double fps)
{
    char buf[32];
    if (std::fabs(fps - std::round(fps)) < 1e-3) snprintf(buf, sizeof(buf), "%d", (int)std::round(fps));
    else snprintf(buf, sizeof(buf), "%.3f", fps);
    std::string s = buf;
    if (s.find('.') != std::string::npos) {
        while (s.back() == '0') s.pop_back();
        if (s.back() == '.') s.pop_back();
    }
    return s;
}

}  // namespace

// ---------------------------------------------------------------------------
// Workspace Switcher Pill (Clean | Studio)

static void DrawWorkspaceSwitcher(WorkspaceMode& mode, int& settingMode, float s)
{
    const ImVec4 activeCol(0.29f, 0.56f, 1.0f, 0.65f);
    const ImVec4 idleCol(0.16f, 0.16f, 0.19f, 0.85f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6 * s);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2 * s, 0));

    const bool isClean = mode == WorkspaceMode::Clean;
    ImGui::PushStyleColor(ImGuiCol_Button, isClean ? activeCol : idleCol);
    if (ImGui::Button("Clean")) {
        mode = WorkspaceMode::Clean;
        settingMode = 0;
    }
    ImGui::PopStyleColor();
    ImGui::SetItemTooltip("Clean Viewport Mode (Tab)");

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, !isClean ? activeCol : idleCol);
    if (ImGui::Button("Studio")) {
        mode = WorkspaceMode::Studio;
        settingMode = 1;
    }
    ImGui::PopStyleColor();
    ImGui::SetItemTooltip("Studio Docked Inspector Mode (Tab)");

    ImGui::PopStyleVar(2);
}

// ---------------------------------------------------------------------------
// Shared Annotation Controls (used by Floating Bar & Studio Inspector)

void App::syncNoteBuffer()
{
    if (!m_seq || frameCount() <= 0) {
        m_annotNoteFrame = -1;
        m_annotNoteBuf[0] = 0;
        return;
    }
    const int fnum = m_seq->frames[m_index].number;
    if (m_annotNoteFrame != fnum) {
        m_annotNoteFrame = fnum;
        const FrameAnnotation* fa = m_annotations.get(fnum);
        if (fa) snprintf(m_annotNoteBuf, sizeof(m_annotNoteBuf), "%s", fa->note.c_str());
        else m_annotNoteBuf[0] = 0;
    }
}

void App::drawAnnotationControls(bool horizontal)
{
    const float s = m_dpiScale;
    const bool hasSeq = m_seq && frameCount() > 0;
    const int fnum = hasSeq ? m_seq->frames[m_index].number : 0;
    if (horizontal) syncNoteBuffer();

    const ImVec4 onCol(0.29f, 0.56f, 1.0f, 0.55f);
    auto toolBtn = [&](const char* label, AnnotTool t, const char* tip) {
        const bool active = m_annotTool == t;
        if (active) ImGui::PushStyleColor(ImGuiCol_Button, onCol);
        if (horizontal) {
            if (ImGui::SmallButton(label)) m_annotTool = (active && t != AnnotTool::Off) ? AnnotTool::Off : t;
        } else {
            if (ImGui::Button(label)) m_annotTool = (active && t != AnnotTool::Off) ? AnnotTool::Off : t;
        }
        if (active) ImGui::PopStyleColor();
        if (tip) ImGui::SetItemTooltip("%s", tip);
    };

    toolBtn("Pan", AnnotTool::Off, "Exit draw mode & pan/zoom (Esc)");
    ImGui::SameLine();
    toolBtn("Pen", AnnotTool::Pen, "Freehand Pen");
    ImGui::SameLine();
    toolBtn("Arrow", AnnotTool::Arrow, "Directional Arrow Callout");
    ImGui::SameLine();
    toolBtn("Rect", AnnotTool::Rect, "Rectangle Callout");
    ImGui::SameLine();
    toolBtn("Circle", AnnotTool::Circle, "Circle Callout");

    static const struct { const char* id; uint32_t col; const char* tip; } swatches[] = {
        { "##sw_red",   IM_COL32(255, 72, 72, 255),  "Red" },
        { "##sw_yel",   IM_COL32(255, 212, 64, 255), "Yellow" },
        { "##sw_cyan",  IM_COL32(64, 215, 255, 255), "Cyan" },
        { "##sw_white", IM_COL32(245, 245, 250, 255),"White" },
    };

    if (horizontal) ImGui::SameLine(0, 10 * s);
    else ImGui::Spacing();

    for (int i = 0; i < 4; ++i) {
        const ImVec4 cv = ImGui::ColorConvertU32ToFloat4(swatches[i].col);
        const bool sel = m_annotColor == swatches[i].col;
        if (sel) ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1, 1, 1, 0.95f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, sel ? 2.0f : 0.0f);
        if (ImGui::ColorButton(swatches[i].id, cv, ImGuiColorEditFlags_NoTooltip, ImVec2(18 * s, 18 * s))) {
            m_annotColor = swatches[i].col;
            if (m_annotTool == AnnotTool::Off) m_annotTool = AnnotTool::Pen;
        }
        ImGui::PopStyleVar();
        if (sel) ImGui::PopStyleColor();
        ImGui::SetItemTooltip("%s", swatches[i].tip);
        if (i < 3) ImGui::SameLine(0, 4 * s);
    }

    if (horizontal) {
        ImGui::SameLine(0, 10 * s);
        ImGui::SetNextItemWidth(76 * s);
        ImGui::SliderFloat("##brsize", &m_annotSize, 1.0f, 12.0f, "%.0f px");
        ImGui::SetItemTooltip("Brush Size");
        ImGui::SameLine(0, 8 * s);
        if (ImGui::SmallButton("Undo") && hasSeq) { m_annotations.undo(fnum); m_annotations.saveSidecar(); }
        ImGui::SameLine();
        if (ImGui::SmallButton("Clear") && hasSeq) {
            m_annotations.clearFrame(fnum);
            m_annotNoteBuf[0] = 0;
            m_annotations.saveSidecar();
        }
        ImGui::SameLine();
        if (m_annotations.visible) ImGui::PushStyleColor(ImGuiCol_Button, onCol);
        if (ImGui::SmallButton(m_annotations.visible ? "Hide" : "Show"))
            m_annotations.visible = !m_annotations.visible;
        if (m_annotations.visible) ImGui::PopStyleColor();

        if (m_annotations.totalAnnotatedFrames() > 0 && hasSeq) {
            ImGui::SameLine(0, 10 * s);
            if (ImGui::SmallButton("< Note")) {
                const int idx = m_annotations.prevAnnotatedIndex(*m_seq, m_index);
                if (idx >= 0) { m_playDir = 0; seek(idx); }
            }
            ImGui::SetItemTooltip("Previous Annotated Frame (,)");
            ImGui::SameLine();
            if (ImGui::SmallButton("Note >")) {
                const int idx = m_annotations.nextAnnotatedIndex(*m_seq, m_index);
                if (idx >= 0) { m_playDir = 0; seek(idx); }
            }
            ImGui::SetItemTooltip("Next Annotated Frame (.)");
        }
    } else {
        ImGui::Spacing();
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::SliderFloat("##brsize_st", &m_annotSize, 1.0f, 12.0f, "Brush: %.0f px");

        const float bw3 = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * 2.0f) / 3.0f;
        if (ImGui::Button("Undo", ImVec2(bw3, 0)) && hasSeq) { m_annotations.undo(fnum); m_annotations.saveSidecar(); }
        ImGui::SameLine();
        if (ImGui::Button("Clear", ImVec2(bw3, 0)) && hasSeq) {
            m_annotations.clearFrame(fnum);
            m_annotNoteBuf[0] = 0;
            m_annotations.saveSidecar();
        }
        ImGui::SameLine();
        if (m_annotations.visible) ImGui::PushStyleColor(ImGuiCol_Button, onCol);
        if (ImGui::Button(m_annotations.visible ? "Visible" : "Hidden", ImVec2(bw3, 0)))
            m_annotations.visible = !m_annotations.visible;
        if (m_annotations.visible) ImGui::PopStyleColor();

        const float bw2 = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        ImGui::BeginDisabled(!hasSeq || m_annotations.totalAnnotatedFrames() == 0);
        if (ImGui::Button("< Prev Annotated", ImVec2(bw2, 0)) && hasSeq) {
            const int idx = m_annotations.prevAnnotatedIndex(*m_seq, m_index);
            if (idx >= 0) { m_playDir = 0; seek(idx); }
        }
        ImGui::SameLine();
        if (ImGui::Button("Next Annotated >", ImVec2(bw2, 0)) && hasSeq) {
            const int idx = m_annotations.nextAnnotatedIndex(*m_seq, m_index);
            if (idx >= 0) { m_playDir = 0; seek(idx); }
        }
        ImGui::EndDisabled();

        syncNoteBuffer();
        ImGui::Spacing();
        ImGui::BeginDisabled(!hasSeq);
        ImGui::TextDisabled("Frame %d Note", fnum);
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextMultiline("##frnote", m_annotNoteBuf, sizeof(m_annotNoteBuf), ImVec2(0, 56 * s))) {
            FrameAnnotation& fa = m_annotations.getOrCreate(fnum);
            fa.note = m_annotNoteBuf;
            m_annotations.dirty = true;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) m_annotations.saveSidecar();
        ImGui::EndDisabled();
    }
}

void App::drawAnnotationBar(float x, float y, bool /*floating*/)
{
    const float s = m_dpiScale;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float alpha = m_workspace == WorkspaceMode::Clean ? std::max(0.92f, m_cleanUiAlpha) : 1.0f;
    ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(std::min(vp->Size.x - 32 * s, 860 * s), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12 * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * s, 8 * s));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.075f, 0.078f, 0.09f, 0.86f));
    ImGui::Begin("##annot_float", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_AlwaysAutoResize);

    drawAnnotationControls(true);
    if (m_seq && frameCount() > 0) {
        syncNoteBuffer();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 66 * s);
        if (ImGui::InputTextWithHint("##clean_note", "Add note for current frame...", m_annotNoteBuf, sizeof(m_annotNoteBuf))) {
            m_annotations.getOrCreate(m_seq->frames[m_index].number).note = m_annotNoteBuf;
            m_annotations.dirty = true;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) m_annotations.saveSidecar();
        ImGui::SameLine();
        if (ImGui::SmallButton("Done")) {
            m_annotBar = false;
            m_annotTool = AnnotTool::Off;
            m_annotations.saveSidecar();
        }
    }

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(4);
}

// ---------------------------------------------------------------------------
// CLEAN MODE (100% Viewport + Floating Auto-Hiding Glassmorphic Top/Bottom Bars)

void App::drawCleanTopPill()
{
    const float s = m_dpiScale;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float topY = vp->Pos.y + 12 * s;
    const float pillW = std::min(vp->Size.x - 28 * s, 1080 * s);

    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + (vp->Size.x - pillW) * 0.5f, topY));
    ImGui::SetNextWindowSize(ImVec2(pillW, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, m_cleanUiAlpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12 * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * s, 7 * s));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.075f, 0.078f, 0.09f, 0.78f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 0.14f));

    ImGui::Begin("##clean_top", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);

    if (ImGui::Button("Menu")) ImGui::OpenPopup("MainMenu");
    drawMainMenu();

    ImGui::SameLine();
    DrawWorkspaceSwitcher(m_workspace, m_settings.workspaceMode, s);

    if (m_seq) {
        ImGui::SameLine(0, 12 * s);
        ImGui::AlignTextToFramePadding();
        const std::string title = ToUtf8(m_seq->displayName());
        ImGui::TextUnformatted(title.c_str());
    }

    // Right-aligned compact production dropdowns: OCIO | Layers | A/B | Annot | QC | Export
    const float bw = 74 * s;
    const float rightGroupW = (m_seq ? 6 : 2) * bw + 36 * s;
    const float rx = std::max(ImGui::GetCursorPosX() + 10 * s, pillW - 12 * s - rightGroupW);
    ImGui::SameLine(rx);

    // 1) OCIO Dropdown
    if (!m_colorManaged) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.45f, 0.15f, 0.45f));
    if (ImGui::Button("OCIO")) ImGui::OpenPopup("##clean_ocio");
    if (!m_colorManaged) ImGui::PopStyleColor();
    if (ImGui::BeginPopup("##clean_ocio")) {
        if (ImGui::Checkbox(tr(S::ColorManaged), &m_colorManaged)) m_colorDirty = true;
        ImGui::Separator();
        drawConfigCombo(240 * s);
        std::string picked;
        if (stackActive()) {
            const int sel = std::clamp(m_stackSel, 0, (int)m_stack.size() - 1);
            if (drawColorSpaceCombo("##c_in", 240 * s, m_stack[sel].input, m_stack[sel].inputAuto, picked)) stackSetInput(sel, picked);
        } else if (drawColorSpaceCombo("##c_in", 240 * s, m_color.input, !m_inputUserChosen, picked)) {
            setInput(picked, true);
        }
        drawDisplayViewCombos(130 * s, 160 * s, 110 * s);
        ImGui::SetNextItemWidth(160 * s);
        ImGui::DragFloat("##c_ev", &m_exposure, 0.02f, -16.0f, 16.0f, "EV %+.2f");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120 * s);
        ImGui::DragFloat("##c_gam", &m_gamma, 0.005f, 0.1f, 4.0f, "\xCE\xB3 %.2f");
        ImGui::SameLine();
        if (ImGui::Button("Reset")) { m_exposure = 0.0f; m_gamma = 1.0f; }
        drawLutButton(240 * s);
        ImGui::EndPopup();
    }

    if (m_seq) {
        ImGui::SameLine();
        // 2) EXR Layers / Stack / Crypto / Denoise Dropdown
        if (ImGui::Button("Layers")) ImGui::OpenPopup("##clean_layers");
        if (ImGui::BeginPopup("##clean_layers")) {
            if (hasLayers() && !stackActive()) drawLayerCombo(240 * s);
            else ImGui::TextDisabled("Single layer / Image");
            ImagePtr own = stackActive() ? nullptr : m_shown;
            if (own && own->valid() && own->hasAlpha && !(m_loadOpts && m_loadOpts->cryptoActive()))
                drawAlphaCombo(240 * s);
            ImGui::Separator();
            if (ImGui::MenuItem("AOV Stack Drawer", nullptr, m_stackPanel)) {
                m_stackPanel = !m_stackPanel;
                if (m_stackPanel) m_cryptoPanel = m_infoPanel = m_filterPanel = false;
            }
            if (ImGui::MenuItem("Cryptomatte Drawer", nullptr, m_cryptoPanel, !stackActive())) {
                m_cryptoPanel = !m_cryptoPanel;
                if (m_cryptoPanel) m_stackPanel = m_infoPanel = m_filterPanel = false;
            }
            if (ImGui::MenuItem("Denoise Filters", nullptr, m_filterPanel)) {
                m_filterPanel = !m_filterPanel;
                if (m_filterPanel) m_stackPanel = m_cryptoPanel = m_infoPanel = false;
            }
            if (ImGui::MenuItem(tr(S::Metadata), "Ctrl+I", m_infoPanel)) {
                m_infoPanel = !m_infoPanel;
                if (m_infoPanel) m_stackPanel = m_cryptoPanel = m_filterPanel = false;
            }
            ImGui::EndPopup();
        }

        ImGui::SameLine();
        // 3) A/B Wipe Dropdown
        drawCompareMenu();

        ImGui::SameLine();
        // 4) QC
        drawQcMenu();

        ImGui::SameLine();
        // 5) Annotations toggle
        const int annotCount = m_annotations.totalAnnotatedFrames();
        const bool annotActive = m_annotBar || m_annotTool != AnnotTool::Off;
        if (annotActive) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.29f, 0.56f, 1.0f, 0.55f));
        char annotLabel[32];
        if (annotCount > 0) snprintf(annotLabel, sizeof(annotLabel), "Annot (%d)", annotCount);
        else snprintf(annotLabel, sizeof(annotLabel), "Annot");
        if (ImGui::Button(annotLabel)) {
            m_annotBar = !m_annotBar;
            if (m_annotBar && m_annotTool == AnnotTool::Off) m_annotTool = AnnotTool::Pen;
            if (!m_annotBar) m_annotTool = AnnotTool::Off;
        }
        if (annotActive) ImGui::PopStyleColor();
        ImGui::SetItemTooltip("Toggle Frame Annotation Toolbar");

        ImGui::SameLine();
        // 6) One-Click Export Dropdown
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.50f, 0.92f, 0.72f));
        if (ImGui::Button("Export")) ImGui::OpenPopup("##clean_export");
        ImGui::PopStyleColor();
        if (ImGui::BeginPopup("##clean_export")) {
            ImGui::TextDisabled("One-Click Presets");
            ImGui::Separator();
            if (ImGui::MenuItem("Client Review (MP4 H.264 CRF 18)")) applyExportPreset(ExportPreset::ClientReview, true);
            if (ImGui::MenuItem("High-Efficiency Archive (MP4 H.265 10-bit)")) applyExportPreset(ExportPreset::ArchiveHEVC, true);
            if (ImGui::MenuItem("Editorial Master (ProRes 422 HQ .mov)")) applyExportPreset(ExportPreset::EditorialMaster, true);
            if (ImGui::MenuItem("Social / Web Loop (WebM VP9)")) applyExportPreset(ExportPreset::WebLoop, true);
            ImGui::Separator();
            ImGui::Checkbox("Bake Frame Annotations", &m_settings.burnAnnotations);
            if (ImGui::MenuItem("Export Dialog & Custom Options...", "Ctrl+E")) openExportDialog();
            ImGui::EndPopup();
        }
    }

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(4);

    if (m_annotBar && m_seq) drawAnnotationBar(vp->Pos.x + vp->Size.x * 0.5f, topY + 46 * s, true);
}

void App::drawCleanBottomPill()
{
    if (!m_seq) return;
    const float s = m_dpiScale;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float timelineH = std::round(22 * s);
    const float h = std::round(timelineH + ImGui::GetFrameHeight() + 24 * s);
    const float w = std::min(vp->Size.x - 32 * s, 980 * s);

    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + (vp->Size.x - w) * 0.5f, vp->Pos.y + vp->Size.y - h - 14 * s));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, m_cleanUiAlpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12 * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * s, 7 * s));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.075f, 0.078f, 0.09f, 0.78f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 0.14f));

    ImGui::Begin("##clean_bottom", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);

    drawTimeline(ImGui::GetContentRegionAvail().x, timelineH);

    // Compact glass transport row
    const int n = frameCount();
    int number = m_seq->frames[m_index].number;
    ImGui::SetNextItemWidth(68 * s);
    ImGui::PushFont(m_fontMono, 0.0f);
    if (ImGui::InputInt("##cframe", &number, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue)) {
        int best = 0;
        for (int i = 0; i < n; ++i)
            if (std::abs(m_seq->frames[i].number - number) < std::abs(m_seq->frames[best].number - number)) best = i;
        m_playDir = 0;
        seek(best);
    }
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::TextDisabled("/ %d", m_seq->frames.back().number);

    ImGui::SameLine(0, 14 * s);
    if (ImGui::SmallButton("|<")) { m_playDir = 0; seek(m_in); }
    ImGui::SameLine(0, 3 * s);
    if (ImGui::SmallButton("-1")) step(-1);
    ImGui::SameLine(0, 3 * s);
    if (m_playDir != 0) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.29f, 0.56f, 1.0f, 0.65f));
    if (ImGui::SmallButton(m_playDir > 0 ? "Pause" : "Play")) setPlaying(m_playDir > 0 ? 0 : 1);
    if (m_playDir != 0) ImGui::PopStyleColor();
    ImGui::SameLine(0, 3 * s);
    if (ImGui::SmallButton("+1")) step(1);
    ImGui::SameLine(0, 3 * s);
    if (ImGui::SmallButton(">|")) { m_playDir = 0; seek(m_out); }

    ImGui::SameLine(0, 12 * s);
    if (ImGui::SmallButton(m_in > 0 ? "[I*" : "[I")) { m_in = m_index; m_out = std::max(m_out, m_in); }
    ImGui::SetItemTooltip("Set In Point (I)");
    ImGui::SameLine(0, 3 * s);
    if (ImGui::SmallButton(m_out < n - 1 ? "O*]" : "O]")) { m_out = m_index; m_in = std::min(m_in, m_out); }
    ImGui::SetItemTooltip("Set Out Point (O)");

    // Right side: Loop, FPS, Zoom
    const char* loopLabel = m_loop == LoopMode::Loop ? tr(S::Loop) : m_loop == LoopMode::Once ? tr(S::Once) : tr(S::PingPong);
    char zoomLabel[24];
    if (m_fit) snprintf(zoomLabel, sizeof(zoomLabel), "%s", tr(S::Fit));
    else snprintf(zoomLabel, sizeof(zoomLabel), "%.0f%%", m_zoom * 100.0f);

    const float rW = 240 * s;
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 10 * s, w - 14 * s - rW));
    if (ImGui::SmallButton(loopLabel)) m_loop = LoopMode(((int)m_loop + 1) % 3);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(76 * s);
    const std::string fpsLbl = FpsText(m_fps) + " fps";
    if (ImGui::BeginCombo("##cfps", fpsLbl.c_str())) {
        for (double f : { 12.0, 23.976, 24.0, 25.0, 29.97, 30.0, 48.0, 60.0 })
            if (ImGui::Selectable(FpsText(f).c_str(), std::fabs(f - m_fps) < 1e-3)) {
                m_fps = f;
                if (m_playDir) setPlaying(m_playDir);
            }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(zoomLabel)) {
        if (m_fit) { m_fit = false; m_zoom = 1.0f; m_panX = m_panY = 0; }
        else m_fit = true;
    }
    ImGui::SetItemTooltip("Toggle 100%% / Fit (Shift+F)");

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(4);
}

void App::drawCleanUI()
{
    const float s = m_dpiScale;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImGuiIO& io = ImGui::GetIO();
    const double now = NowSec();

    const bool popupOpen = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    const bool overTop = io.MousePos.y < vp->Pos.y + 72 * s;
    const bool overBot = io.MousePos.y > vp->Pos.y + vp->Size.y - 125 * s;
    const bool mouseMoved = (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f || io.MouseWheel != 0.0f ||
                             ImGui::IsMouseDown(0) || ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1));

    if (!m_seq || m_annotBar || m_scrubbing || popupOpen || overTop || overBot || mouseMoved)
        m_cleanLastActive = now;

    const double idle = now - m_cleanLastActive;
    const float targetAlpha = idle < 2.0 ? 1.0f : 0.0f;
    const float dt = std::clamp(io.DeltaTime, 0.005f, 0.1f);
    if (targetAlpha > m_cleanUiAlpha) m_cleanUiAlpha = std::min(1.0f, m_cleanUiAlpha + dt * 7.0f);
    else if (targetAlpha < m_cleanUiAlpha) m_cleanUiAlpha = std::max(0.0f, m_cleanUiAlpha - dt * 3.0f);

    m_topBarH = 0.0f;
    m_bottomBarH = 0.0f;
    m_vpTop = 0.0f;
    m_vpBottom = 0.0f;
    m_leftPanelW = 0.0f;

    if (m_cryptoPanel || m_stackPanel) m_infoPanel = false;
    if (m_cryptoPanel || m_stackPanel || m_infoPanel) m_filterPanel = false;
    const bool panel = m_seq && (m_cryptoPanel || m_stackPanel || m_infoPanel || m_filterPanel);
    m_rightPanelW = panel ? std::round((m_stackPanel || m_filterPanel ? 330 : m_cryptoPanel ? 310 : 360) * s) : 0.0f;
    m_panelW = m_rightPanelW;

    if (m_rightPanelW > 0) {
        const float px = vp->Pos.x + vp->Size.x - m_rightPanelW;
        if (m_stackPanel) drawStackPanel(px, vp->Pos.y, m_rightPanelW, vp->Size.y);
        else if (m_cryptoPanel) drawCryptoPanel(px, vp->Pos.y, m_rightPanelW, vp->Size.y);
        else if (m_filterPanel) drawFilterPanel(px, vp->Pos.y, m_rightPanelW, vp->Size.y);
        else drawInfoPanel(px, vp->Pos.y, m_rightPanelW, vp->Size.y);
    }

    if (m_cleanUiAlpha > 0.02f) {
        drawCleanTopPill();
        drawCleanBottomPill();
    }

    const float vx = vp->Pos.x, vy = vp->Pos.y;
    const float vw = std::max(1.0f, vp->Size.x - m_rightPanelW), vh = vp->Size.y;
    handleViewerInput(vx, vy, vw, vh);
    if (!m_seq) drawEmptyState(vx, vy, vw, vh);
    drawOverlays(vx, vy, vw, vh);
}

// ---------------------------------------------------------------------------
// STUDIO MODE (#141416 Sharp Docked Inspector Layout)

void App::drawStudioTopBar(float w)
{
    const float s = m_dpiScale;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float h = m_vpTop;
    const float frameH = ImGui::GetFrameHeight();

    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10 * s, std::floor((h - frameH) * 0.5f)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.078f, 0.078f, 0.086f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1, 1, 1, 0.10f));

    ImGui::Begin("##studio_top", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);

    if (ImGui::Button("Menu")) ImGui::OpenPopup("MainMenu");
    drawMainMenu();

    ImGui::SameLine();
    DrawWorkspaceSwitcher(m_workspace, m_settings.workspaceMode, s);

    if (m_seq) {
        ImGui::SameLine(0, 14 * s);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(ToUtf8(m_seq->displayName()).c_str());
        if (!VersionToken(*m_seq).empty()) {
            ImGui::SameLine();
            drawVersionCombo();
        }
        if (m_shown && m_shown->valid()) {
            ImGui::SameLine(0, 10 * s);
            ImGui::TextDisabled("%d\xC3\x97%d  \xC2\xB7  %d frames", m_shown->fullWidth(), m_shown->fullHeight(), frameCount());
        }
    }

    // Right utility buttons
    const float rightW = (m_seq ? 370 : 120) * s;
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 10 * s, w - 10 * s - rightW));
    if (m_seq) {
        const ImVec4 onCol(0.29f, 0.56f, 1.0f, 0.45f);
        drawCompareMenu();
        ImGui::SameLine();
        drawQcMenu();
        ImGui::SameLine();
        if (m_stackPanel) ImGui::PushStyleColor(ImGuiCol_Button, onCol);
        if (ImGui::Button("Stack")) {
            m_stackPanel = !m_stackPanel;
            if (m_stackPanel) m_filterPanel = false;
        }
        if (m_stackPanel) ImGui::PopStyleColor();
        ImGui::SameLine();
        if (m_filterPanel || denoiseInUse()) ImGui::PushStyleColor(ImGuiCol_Button, onCol);
        if (ImGui::Button("Denoise")) {
            m_filterPanel = !m_filterPanel;
            if (m_filterPanel) m_stackPanel = false;
        }
        if (m_filterPanel || denoiseInUse()) ImGui::PopStyleColor();
        ImGui::SameLine();
        if (m_scopesOpen) ImGui::PushStyleColor(ImGuiCol_Button, onCol);
        if (ImGui::Button("Scopes")) m_scopesOpen = !m_scopesOpen;
        if (m_scopesOpen) ImGui::PopStyleColor();
        ImGui::SameLine();
    }
    if (ImGui::Button(m_fullscreen ? "Exit FS" : "Full (F)")) defer([this] { toggleFullscreen(); });

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
}

void App::drawStudioLeftInspector(float x, float y, float w, float h)
{
    const float s = m_dpiScale;
    ImGui::SetNextWindowPos(ImVec2(x, y));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * s, 10 * s));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.078f, 0.078f, 0.086f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1, 1, 1, 0.10f));

    ImGui::Begin("##studio_left", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    ImGui::SeparatorText("OCIO Color Management");
    if (ImGui::Checkbox(tr(S::ColorManaged), &m_colorManaged)) m_colorDirty = true;

    const float fullW = ImGui::GetContentRegionAvail().x;
    ImGui::TextDisabled("%s", tr(S::Config));
    drawConfigCombo(fullW);

    ImGui::TextDisabled("%s", tr(S::Input));
    std::string picked;
    if (stackActive()) {
        const int sel = std::clamp(m_stackSel, 0, (int)m_stack.size() - 1);
        if (drawColorSpaceCombo("##s_in", fullW, m_stack[sel].input, m_stack[sel].inputAuto, picked)) stackSetInput(sel, picked);
    } else if (drawColorSpaceCombo("##s_in", fullW, m_color.input, !m_inputUserChosen, picked)) {
        setInput(picked, true);
    }

    drawDisplayViewCombos(fullW, fullW, m_color.looks().empty() ? 0.0f : fullW, true);

    ImGui::Spacing();
    ImGui::SetNextItemWidth(fullW * 0.52f);
    ImGui::DragFloat("##s_ev", &m_exposure, 0.02f, -16.0f, 16.0f, "EV %+.2f");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(fullW * 0.45f);
    ImGui::DragFloat("##s_gam", &m_gamma, 0.005f, 0.1f, 4.0f, "\xCE\xB3 %.2f");
    const float halfW = (fullW - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    if (ImGui::Button("Reset Grade", ImVec2(halfW, 0))) { m_exposure = 0.0f; m_gamma = 1.0f; }
    ImGui::SameLine();
    drawLutButton(halfW);

    if (m_seq) {
        ImGui::Spacing();
        ImGui::SeparatorText("EXR Layers & Channels");
        if (hasLayers() && !stackActive()) {
            ImGui::TextDisabled("Active Layer / AOV");
            drawLayerCombo(fullW);
        } else {
            ImGui::TextDisabled("Single layer sequence");
        }

        ImagePtr own = stackActive() ? nullptr : m_shown;
        if (own && own->valid() && own->hasAlpha && !(m_loadOpts && m_loadOpts->cryptoActive())) {
            ImGui::TextDisabled("%s", tr(S::Alpha));
            drawAlphaCombo(fullW);
        }

        static const char* chNames[] = { "RGB", "Red", "Green", "Blue", "Alpha", "Luma" };
        int ch = (int)m_channel;
        ImGui::SetNextItemWidth(halfW);
        if (ImGui::Combo("##s_ch", &ch, chNames, 6)) m_channel = (ChannelMode)ch;
        ImGui::SameLine();
        static const int proxies[] = { 1, 2, 4 };
        char pLbl[32];
        snprintf(pLbl, sizeof(pLbl), "Proxy 1:%d", m_proxy);
        ImGui::SetNextItemWidth(halfW);
        if (ImGui::BeginCombo("##s_px", pLbl)) {
            for (int px : proxies) {
                char item[32];
                snprintf(item, sizeof(item), "1:%d", px);
                if (ImGui::Selectable(item, m_proxy == px)) m_proxy = px;
            }
            ImGui::EndCombo();
        }

        if (!stackActive()) {
            ImGui::Spacing();
            ImGui::SeparatorText("Cryptomatte Pass");
            drawCryptoBody();
        }
    }

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
}

void App::drawStudioRightInspector(float x, float y, float w, float h)
{
    const float s = m_dpiScale;
    ImGui::SetNextWindowPos(ImVec2(x, y));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * s, 10 * s));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.078f, 0.078f, 0.086f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1, 1, 1, 0.10f));

    ImGui::Begin("##studio_right", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    // Top tab selector
    const float tabW = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    const ImVec4 activeTab(0.29f, 0.56f, 1.0f, 0.55f);
    if (m_studioRightTab == 0) ImGui::PushStyleColor(ImGuiCol_Button, activeTab);
    if (ImGui::Button("Export & Review", ImVec2(tabW, 0))) m_studioRightTab = 0;
    if (m_studioRightTab == 0) ImGui::PopStyleColor();
    ImGui::SameLine();
    if (m_studioRightTab == 1) ImGui::PushStyleColor(ImGuiCol_Button, activeTab);
    if (ImGui::Button("Metadata & QC", ImVec2(tabW, 0))) m_studioRightTab = 1;
    if (m_studioRightTab == 1) ImGui::PopStyleColor();
    ImGui::Spacing();

    if (!m_seq) {
        ImGui::TextDisabled("Open an image sequence to inspect metadata, annotate frames, or export.");
    } else if (m_studioRightTab == 0) {
        // --- Tab 0: One-Click Export Presets, Annotations, A/B Compare ---
        ImGui::SeparatorText("One-Click Export Presets");
        const float fullW = ImGui::GetContentRegionAvail().x;
        const bool canExport = m_shown && m_shown->valid() && !m_exporter;
        ImGui::BeginDisabled(!canExport);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.42f, 0.78f, 0.55f));
        if (ImGui::Button("Client Review  (H.264 MP4)", ImVec2(fullW, 0))) applyExportPreset(ExportPreset::ClientReview, true);
        ImGui::SetItemTooltip("CRF 18 yuv420p, faststart, auto-bakes annotations if present");
        ImGui::PopStyleColor();

        if (ImGui::Button("High-Efficiency Archive  (H.265 10-bit)", ImVec2(fullW, 0))) applyExportPreset(ExportPreset::ArchiveHEVC, true);
        if (ImGui::Button("Editorial Master  (ProRes 422 HQ .mov)", ImVec2(fullW, 0))) applyExportPreset(ExportPreset::EditorialMaster, true);
        if (ImGui::Button("Social / Web Loop  (WebM VP9)", ImVec2(fullW, 0))) applyExportPreset(ExportPreset::WebLoop, true);
        ImGui::EndDisabled();

        ImGui::Checkbox("Bake Annotations", &m_settings.burnAnnotations);
        ImGui::SameLine();
        ImGui::Checkbox("Burn-In", &m_settings.burnIn);
        if (ImGui::Button("Custom Export Settings... (Ctrl+E)", ImVec2(fullW, 0))) openExportDialog();

        ImGui::Spacing();
        ImGui::SeparatorText("Frame Annotations");
        drawAnnotationControls(false);

        ImGui::Spacing();
        ImGui::SeparatorText("A/B Split Compare");
        if (!compareActive()) {
            ImGui::BeginDisabled(stackActive());
            if (ImGui::Button("Load Slot B Reference...", ImVec2(fullW, 0))) {
                defer([this] {
                    const std::wstring p = ShowOpenFileDialog(m_hwnd, false, FromUtf8(tr(S::CompareWith)).c_str());
                    if (!p.empty()) setCompare(p);
                });
            }
            ImGui::EndDisabled();
        } else {
            ImGui::TextDisabled("B: %s", ToUtf8(m_cmpSeq->displayName()).c_str());
            const float bw5 = (fullW - ImGui::GetStyle().ItemSpacing.x * 4) / 5.0f;
            auto pill = [&](const char* lbl, bool on, auto fn) {
                if (on) ImGui::PushStyleColor(ImGuiCol_Button, activeTab);
                if (ImGui::Button(lbl, ImVec2(bw5, 0))) fn();
                if (on) ImGui::PopStyleColor();
            };
            pill("A", m_cmpMode == CompareMode::Toggle && !m_cmpSwap, [&] { m_cmpMode = CompareMode::Toggle; m_cmpSwap = false; });
            ImGui::SameLine();
            pill("B", m_cmpMode == CompareMode::Toggle && m_cmpSwap, [&] { m_cmpMode = CompareMode::Toggle; m_cmpSwap = true; });
            ImGui::SameLine();
            pill("Wipe", m_cmpMode == CompareMode::Wipe, [&] { m_cmpMode = CompareMode::Wipe; });
            ImGui::SameLine();
            pill("Diff", m_cmpMode == CompareMode::Difference, [&] { m_cmpMode = CompareMode::Difference; });
            ImGui::SameLine();
            pill("Side", m_cmpMode == CompareMode::SideBySide, [&] { m_cmpMode = CompareMode::SideBySide; });
            if (m_cmpMode == CompareMode::Wipe) {
                if (ImGui::RadioButton("Vertical", !m_wipeHorizontal)) m_wipeHorizontal = false;
                ImGui::SameLine();
                if (ImGui::RadioButton("Horizontal", m_wipeHorizontal)) m_wipeHorizontal = true;
            }
            const float bw2 = (fullW - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            if (ImGui::Button("Swap (X)", ImVec2(bw2, 0))) m_cmpSwap = !m_cmpSwap;
            ImGui::SameLine();
            if (ImGui::Button("Clear B", ImVec2(bw2, 0))) clearCompare();
        }
    } else {
        // --- Tab 1: Metadata & QC ---
        ImGui::SeparatorText("Pixel QC Checks");
        const float fullW = ImGui::GetContentRegionAvail().x;
        const float bw2 = (fullW - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (ImGui::RadioButton("Off", m_check == CheckMode::Off)) setCheck(CheckMode::Off);
        ImGui::SameLine();
        if (ImGui::RadioButton("False Color", m_check == CheckMode::FalseColor)) setCheck(CheckMode::FalseColor);
        if (ImGui::RadioButton("Bad Pixels", m_check == CheckMode::BadPixels)) setCheck(CheckMode::BadPixels);
        ImGui::SameLine();
        if (ImGui::RadioButton("Zebra", m_check == CheckMode::Zebra)) setCheck(CheckMode::Zebra);
        ImGui::Checkbox("Safe Guides", &m_settings.guideSafe);
        ImGui::SameLine();
        ImGui::Checkbox("Thirds", &m_settings.guideThirds);
        ImGui::SameLine();
        ImGui::Checkbox("Center", &m_settings.guideCenter);
        if (ImGui::Button("Frame Report...", ImVec2(bw2, 0))) m_reportOpen = true;
        ImGui::SameLine();
        if (ImGui::Button("Batch Export...", ImVec2(bw2, 0))) openBatchDialog();

        ImGui::Spacing();
        ImGui::SeparatorText("File Metadata");
        drawInfoBody();
    }

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
}

void App::drawStudioBottomDock(float x, float y, float w, float h)
{
    const float s = m_dpiScale;
    const float timelineH = std::round(26 * s);

    ImGui::SetNextWindowPos(ImVec2(x, y));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * s, 6 * s));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.078f, 0.078f, 0.086f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1, 1, 1, 0.10f));

    ImGui::Begin("##studio_bottom", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);

    drawTimeline(ImGui::GetContentRegionAvail().x, timelineH);
    drawTransport();

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
}

void App::drawStudioUI()
{
    const float s = m_dpiScale;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    m_cleanUiAlpha = 1.0f;

    const float topH = std::round(44 * s);
    const float timelineH = std::round(26 * s);
    const float botH = std::round(timelineH + ImGui::GetFrameHeight() + 26 * s);

    float leftW = std::round(std::clamp(vp->Size.x * 0.21f, 255 * s, 315 * s));
    float rightW = std::round(std::clamp(vp->Size.x * 0.22f, 275 * s, 335 * s));
    if (vp->Size.x - leftW - rightW < 360 * s) {
        const float maxSide = std::max(180 * s, (vp->Size.x - 360 * s) * 0.5f);
        leftW = std::min(leftW, maxSide);
        rightW = std::min(rightW, maxSide);
    }

    m_vpTop = topH;
    m_vpBottom = botH;
    m_topBarH = topH;
    m_bottomBarH = botH;
    m_leftPanelW = leftW;
    m_rightPanelW = rightW;
    m_panelW = rightW;

    const float midH = std::max(1.0f, vp->Size.y - topH - botH);

    drawStudioTopBar(vp->Size.x);
    if (m_seq && (m_stackPanel || m_filterPanel)) {
        if (m_stackPanel) drawStackPanel(vp->Pos.x, vp->Pos.y + topH, leftW, midH);
        else drawFilterPanel(vp->Pos.x, vp->Pos.y + topH, leftW, midH);
    } else {
        drawStudioLeftInspector(vp->Pos.x, vp->Pos.y + topH, leftW, midH);
    }
    drawStudioRightInspector(vp->Pos.x + vp->Size.x - rightW, vp->Pos.y + topH, rightW, midH);
    drawStudioBottomDock(vp->Pos.x, vp->Pos.y + vp->Size.y - botH, vp->Size.x, botH);

    const float vx = vp->Pos.x + leftW;
    const float vy = vp->Pos.y + topH;
    const float vw = std::max(1.0f, vp->Size.x - leftW - rightW);
    const float vh = midH;
    handleViewerInput(vx, vy, vw, vh);
    if (!m_seq) drawEmptyState(vx, vy, vw, vh);
    drawOverlays(vx, vy, vw, vh);
}
