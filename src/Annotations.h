#pragma once
#include "Sequence.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct ImDrawList;

enum class AnnotTool : int { Off = 0, Pen, Arrow, Rect, Circle };

struct AnnotPoint {
    float x = 0.0f;
    float y = 0.0f;
};

struct AnnotStroke {
    AnnotTool tool = AnnotTool::Pen;
    uint32_t color = 0xFF4040FF;   // IM_COL32 (R,G,B,A)
    float thickness = 3.0f;        // logical px at 1080p reference
    std::vector<AnnotPoint> points;
};

struct FrameAnnotation {
    std::vector<AnnotStroke> strokes;
    std::string note;
};

class AnnotationStore {
public:
    bool visible = true;
    bool dirty = false;
    std::wstring sidecarPath;

    void clear();
    bool hasFrame(int frameNum) const;
    const FrameAnnotation* get(int frameNum) const;
    FrameAnnotation& getOrCreate(int frameNum);

    void addStroke(int frameNum, const AnnotStroke& stroke);
    void undo(int frameNum);
    void clearFrame(int frameNum);
    int totalAnnotatedFrames() const;

    int prevAnnotatedIndex(const Sequence& seq, int currentIndex) const;
    int nextAnnotatedIndex(const Sequence& seq, int currentIndex) const;

    bool saveSidecar() const;
    bool loadSidecar(const std::wstring& path);

    void drawImGui(ImDrawList* dl, float x0, float y0, float x1, float y1, int frameNum,
                   float dpiScale, const AnnotStroke* activePreview = nullptr) const;

    void rasterize(uint8_t* px, int width, int height, int channels, bool sixteenBit, int frameNum) const;

private:
    std::map<int, FrameAnnotation> m_frames;
};

std::wstring DefaultAnnotationSidecarPath(const Sequence& seq);
