#include "Annotations.h"
#include "Platform.h"

#include <windows.h>
#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace {

std::string EscapeJson(const std::string& s)
{
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                snprintf(buf, sizeof(buf), "\\u%04x", c);
                out += buf;
            } else {
                out.push_back((char)c);
            }
        }
    }
    return out;
}

const char* ToolName(AnnotTool t)
{
    switch (t) {
    case AnnotTool::Pen: return "pen";
    case AnnotTool::Arrow: return "arrow";
    case AnnotTool::Rect: return "rect";
    case AnnotTool::Circle: return "circle";
    default: return "off";
    }
}

AnnotTool ParseTool(const std::string& s)
{
    if (s == "pen") return AnnotTool::Pen;
    if (s == "arrow") return AnnotTool::Arrow;
    if (s == "rect") return AnnotTool::Rect;
    if (s == "circle") return AnnotTool::Circle;
    return AnnotTool::Pen;
}

// Minimal JSON reader tailored to our sidecar schema.
struct JsonReader {
    const std::string& src;
    size_t i = 0;

    void skipWs()
    {
        while (i < src.size() && std::isspace((unsigned char)src[i])) ++i;
    }

    bool consume(char c)
    {
        skipWs();
        if (i < src.size() && src[i] == c) { ++i; return true; }
        return false;
    }

    bool parseString(std::string& out)
    {
        skipWs();
        if (i >= src.size() || src[i] != '"') return false;
        ++i;
        out.clear();
        while (i < src.size()) {
            char c = src[i++];
            if (c == '"') return true;
            if (c == '\\' && i < src.size()) {
                char e = src[i++];
                switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parseNumber(double& out)
    {
        skipWs();
        if (i >= src.size()) return false;
        char* end = nullptr;
        out = std::strtod(src.c_str() + i, &end);
        if (end == src.c_str() + i) return false;
        i = (size_t)(end - src.c_str());
        return true;
    }

    bool skipValue()
    {
        skipWs();
        if (i >= src.size()) return false;
        char c = src[i];
        if (c == '"') {
            std::string dummy;
            return parseString(dummy);
        }
        if (c == '{') {
            ++i;
            if (consume('}')) return true;
            for (;;) {
                std::string k;
                if (!parseString(k) || !consume(':') || !skipValue()) return false;
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
        }
        if (c == '[') {
            ++i;
            if (consume(']')) return true;
            for (;;) {
                if (!skipValue()) return false;
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
        }
        while (i < src.size() && src[i] != ',' && src[i] != '}' && src[i] != ']' && !std::isspace((unsigned char)src[i])) ++i;
        return true;
    }
};

void DrawStrokeImGui(ImDrawList* dl, float x0, float y0, float x1, float y1, const AnnotStroke& st, float scale)
{
    if (st.points.empty()) return;
    const float w = x1 - x0, h = y1 - y0;
    if (w <= 1.0f || h <= 1.0f) return;
    auto pt = [&](const AnnotPoint& p) { return ImVec2(x0 + p.x * w, y0 + p.y * h); };
    const float thick = std::max(1.0f, st.thickness * scale);

    switch (st.tool) {
    case AnnotTool::Pen: {
        if (st.points.size() == 1) {
            dl->AddCircleFilled(pt(st.points[0]), thick * 0.6f, st.color);
        } else {
            for (size_t i = 1; i < st.points.size(); ++i)
                dl->AddLine(pt(st.points[i - 1]), pt(st.points[i]), st.color, thick);
        }
        break;
    }
    case AnnotTool::Arrow: {
        const ImVec2 a = pt(st.points.front()), b = pt(st.points.back());
        dl->AddLine(a, b, st.color, thick);
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float len = std::hypot(dx, dy);
        if (len > 4.0f) {
            const float ux = dx / len, uy = dy / len;
            const float head = std::clamp(len * 0.25f, 10.0f * scale, 22.0f * scale);
            const float spread = head * 0.45f;
            const ImVec2 base(b.x - ux * head, b.y - uy * head);
            const ImVec2 p1(base.x - uy * spread, base.y + ux * spread);
            const ImVec2 p2(base.x + uy * spread, base.y - ux * spread);
            dl->AddTriangleFilled(b, p1, p2, st.color);
        }
        break;
    }
    case AnnotTool::Rect: {
        const ImVec2 a = pt(st.points.front()), b = pt(st.points.back());
        const ImVec2 r0(std::min(a.x, b.x), std::min(a.y, b.y));
        const ImVec2 r1(std::max(a.x, b.x), std::max(a.y, b.y));
        dl->AddRect(r0, r1, st.color, 3.0f * scale, 0, thick);
        break;
    }
    case AnnotTool::Circle: {
        const ImVec2 a = pt(st.points.front()), b = pt(st.points.back());
        const ImVec2 center((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
        const float rx = std::fabs(b.x - a.x) * 0.5f, ry = std::fabs(b.y - a.y) * 0.5f;
        if (rx > 1.0f && ry > 1.0f)
            dl->AddEllipse(center, ImVec2(rx, ry), st.color, 0.0f, 48, thick);
        break;
    }
    default: break;
    }
}

inline void BlendPixel(uint8_t* px, int width, int height, int channels, bool sixteenBit,
                       int x, int y, uint8_t r, uint8_t g, uint8_t b, float alpha)
{
    if (x < 0 || y < 0 || x >= width || y >= height || alpha <= 0.002f) return;
    alpha = std::min(1.0f, alpha);
    const size_t idx = (size_t(y) * width + x) * channels;
    if (!sixteenBit) {
        px[idx + 0] = (uint8_t)std::lround(px[idx + 0] * (1.0f - alpha) + r * alpha);
        px[idx + 1] = (uint8_t)std::lround(px[idx + 1] * (1.0f - alpha) + g * alpha);
        px[idx + 2] = (uint8_t)std::lround(px[idx + 2] * (1.0f - alpha) + b * alpha);
        if (channels == 4) px[idx + 3] = (uint8_t)std::max<int>(px[idx + 3], (int)std::lround(alpha * 255.0f));
    } else {
        uint16_t* p16 = reinterpret_cast<uint16_t*>(px) + idx;
        const float r16 = r * 257.0f, g16 = g * 257.0f, b16 = b * 257.0f;
        p16[0] = (uint16_t)std::lround(p16[0] * (1.0f - alpha) + r16 * alpha);
        p16[1] = (uint16_t)std::lround(p16[1] * (1.0f - alpha) + g16 * alpha);
        p16[2] = (uint16_t)std::lround(p16[2] * (1.0f - alpha) + b16 * alpha);
        if (channels == 4) p16[3] = (uint16_t)std::max<int>(p16[3], (int)std::lround(alpha * 65535.0f));
    }
}

void DrawSegmentRaster(uint8_t* px, int width, int height, int channels, bool sixteenBit,
                       float x0, float y0, float x1, float y1, float radius,
                       uint8_t r, uint8_t g, uint8_t b, float baseAlpha)
{
    const int minX = std::max(0, (int)std::floor(std::min(x0, x1) - radius - 1.5f));
    const int maxX = std::min(width - 1, (int)std::ceil(std::max(x0, x1) + radius + 1.5f));
    const int minY = std::max(0, (int)std::floor(std::min(y0, y1) - radius - 1.5f));
    const int maxY = std::min(height - 1, (int)std::ceil(std::max(y0, y1) + radius + 1.5f));
    const float dx = x1 - x0, dy = y1 - y0;
    const float lenSq = dx * dx + dy * dy;
    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            const float pxC = x + 0.5f, pyC = y + 0.5f;
            float t = lenSq > 1e-6f ? ((pxC - x0) * dx + (pyC - y0) * dy) / lenSq : 0.0f;
            t = std::clamp(t, 0.0f, 1.0f);
            const float dist = std::hypot(pxC - (x0 + t * dx), pyC - (y0 + t * dy));
            const float cov = std::clamp(radius + 0.6f - dist, 0.0f, 1.0f);
            if (cov > 0.0f) BlendPixel(px, width, height, channels, sixteenBit, x, y, r, g, b, baseAlpha * cov);
        }
    }
}

void FillTriangleRaster(uint8_t* px, int width, int height, int channels, bool sixteenBit,
                        float ax, float ay, float bx, float by, float cx, float cy,
                        uint8_t r, uint8_t g, uint8_t b, float baseAlpha)
{
    const int minX = std::max(0, (int)std::floor(std::min({ ax, bx, cx })));
    const int maxX = std::min(width - 1, (int)std::ceil(std::max({ ax, bx, cx })));
    const int minY = std::max(0, (int)std::floor(std::min({ ay, by, cy })));
    const int maxY = std::min(height - 1, (int)std::ceil(std::max({ ay, by, cy })));
    auto edge = [](float x1, float y1, float x2, float y2, float px, float py) {
        return (px - x1) * (y2 - y1) - (py - y1) * (x2 - x1);
    };
    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            const float pxC = x + 0.5f, pyC = y + 0.5f;
            const float e1 = edge(ax, ay, bx, by, pxC, pyC);
            const float e2 = edge(bx, by, cx, cy, pxC, pyC);
            const float e3 = edge(cx, cy, ax, ay, pxC, pyC);
            if ((e1 >= 0 && e2 >= 0 && e3 >= 0) || (e1 <= 0 && e2 <= 0 && e3 <= 0))
                BlendPixel(px, width, height, channels, sixteenBit, x, y, r, g, b, baseAlpha);
        }
    }
}

}  // namespace

std::wstring DefaultAnnotationSidecarPath(const Sequence& seq)
{
    std::wstring base = SequenceBaseName(seq);
    return seq.directory + L"\\.lumen_" + base + L"_annotations.json";
}

void AnnotationStore::clear()
{
    m_frames.clear();
    dirty = false;
    sidecarPath.clear();
}

bool AnnotationStore::hasFrame(int frameNum) const
{
    auto it = m_frames.find(frameNum);
    return it != m_frames.end() && (!it->second.strokes.empty() || !it->second.note.empty());
}

const FrameAnnotation* AnnotationStore::get(int frameNum) const
{
    auto it = m_frames.find(frameNum);
    return it != m_frames.end() ? &it->second : nullptr;
}

FrameAnnotation& AnnotationStore::getOrCreate(int frameNum)
{
    return m_frames[frameNum];
}

void AnnotationStore::addStroke(int frameNum, const AnnotStroke& stroke)
{
    if (stroke.points.empty()) return;
    m_frames[frameNum].strokes.push_back(stroke);
    dirty = true;
}

void AnnotationStore::undo(int frameNum)
{
    auto it = m_frames.find(frameNum);
    if (it == m_frames.end() || it->second.strokes.empty()) return;
    it->second.strokes.pop_back();
    if (it->second.strokes.empty() && it->second.note.empty()) m_frames.erase(it);
    dirty = true;
}

void AnnotationStore::clearFrame(int frameNum)
{
    if (m_frames.erase(frameNum) > 0) dirty = true;
}

int AnnotationStore::totalAnnotatedFrames() const
{
    int count = 0;
    for (const auto& kv : m_frames)
        if (!kv.second.strokes.empty() || !kv.second.note.empty()) ++count;
    return count;
}

int AnnotationStore::prevAnnotatedIndex(const Sequence& seq, int currentIndex) const
{
    for (int i = currentIndex - 1; i >= 0; --i)
        if (hasFrame(seq.frames[i].number)) return i;
    for (int i = (int)seq.frames.size() - 1; i > currentIndex; --i)
        if (hasFrame(seq.frames[i].number)) return i;
    return -1;
}

int AnnotationStore::nextAnnotatedIndex(const Sequence& seq, int currentIndex) const
{
    const int n = (int)seq.frames.size();
    for (int i = currentIndex + 1; i < n; ++i)
        if (hasFrame(seq.frames[i].number)) return i;
    for (int i = 0; i < currentIndex; ++i)
        if (hasFrame(seq.frames[i].number)) return i;
    return -1;
}

bool AnnotationStore::saveSidecar() const
{
    if (sidecarPath.empty()) return false;
    if (totalAnnotatedFrames() == 0) {
        DeleteFileW(sidecarPath.c_str());
        return true;
    }

    std::ostringstream o;
    o << "{\n  \"version\": 1,\n  \"frames\": {\n";
    bool firstFrame = true;
    for (const auto& kv : m_frames) {
        const FrameAnnotation& fa = kv.second;
        if (fa.strokes.empty() && fa.note.empty()) continue;
        if (!firstFrame) o << ",\n";
        firstFrame = false;
        o << "    \"" << kv.first << "\": {\n";
        o << "      \"note\": \"" << EscapeJson(fa.note) << "\",\n";
        o << "      \"strokes\": [";
        for (size_t si = 0; si < fa.strokes.size(); ++si) {
            const AnnotStroke& st = fa.strokes[si];
            if (si > 0) o << ",";
            o << "\n        {\"tool\": \"" << ToolName(st.tool) << "\", \"color\": " << st.color
              << ", \"thickness\": " << st.thickness << ", \"points\": [";
            for (size_t pi = 0; pi < st.points.size(); ++pi) {
                if (pi > 0) o << ", ";
                o << "[" << st.points[pi].x << ", " << st.points[pi].y << "]";
            }
            o << "]}";
        }
        o << (fa.strokes.empty() ? "]\n" : "\n      ]\n");
        o << "    }";
    }
    o << "\n  }\n}\n";

    std::ofstream f(sidecarPath, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    const std::string data = o.str();
    f.write(data.data(), (std::streamsize)data.size());
    return f.good();
}

bool AnnotationStore::loadSidecar(const std::wstring& path)
{
    m_frames.clear();
    sidecarPath = path;
    dirty = false;
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream buf;
    buf << f.rdbuf();
    const std::string src = buf.str();
    if (src.empty()) return false;

    JsonReader r{ src, 0 };
    if (!r.consume('{')) return false;
    if (r.consume('}')) return true;

    for (;;) {
        std::string topKey;
        if (!r.parseString(topKey) || !r.consume(':')) return false;
        if (topKey == "frames") {
            if (!r.consume('{')) return false;
            if (!r.consume('}')) {
                for (;;) {
                    std::string fKey;
                    if (!r.parseString(fKey) || !r.consume(':') || !r.consume('{')) return false;
                    const int frameNum = std::atoi(fKey.c_str());
                    FrameAnnotation fa;
                    if (!r.consume('}')) {
                        for (;;) {
                            std::string k;
                            if (!r.parseString(k) || !r.consume(':')) return false;
                            if (k == "note") {
                                if (!r.parseString(fa.note)) return false;
                            } else if (k == "strokes") {
                                if (!r.consume('[')) return false;
                                if (!r.consume(']')) {
                                    for (;;) {
                                        if (!r.consume('{')) return false;
                                        AnnotStroke st;
                                        if (!r.consume('}')) {
                                            for (;;) {
                                                std::string sk;
                                                if (!r.parseString(sk) || !r.consume(':')) return false;
                                                if (sk == "tool") {
                                                    std::string ts;
                                                    if (!r.parseString(ts)) return false;
                                                    st.tool = ParseTool(ts);
                                                } else if (sk == "color") {
                                                    double v = 0;
                                                    if (!r.parseNumber(v)) return false;
                                                    st.color = (uint32_t)v;
                                                } else if (sk == "thickness") {
                                                    double v = 3.0;
                                                    if (!r.parseNumber(v)) return false;
                                                    st.thickness = (float)v;
                                                } else if (sk == "points") {
                                                    if (!r.consume('[')) return false;
                                                    if (!r.consume(']')) {
                                                        for (;;) {
                                                            double px = 0, py = 0;
                                                            if (!r.consume('[') || !r.parseNumber(px) || !r.consume(',') ||
                                                                !r.parseNumber(py) || !r.consume(']')) return false;
                                                            st.points.push_back({ (float)px, (float)py });
                                                            if (r.consume(']')) break;
                                                            if (!r.consume(',')) return false;
                                                        }
                                                    }
                                                } else {
                                                    if (!r.skipValue()) return false;
                                                }
                                                if (r.consume('}')) break;
                                                if (!r.consume(',')) return false;
                                            }
                                        }
                                        if (!st.points.empty()) fa.strokes.push_back(std::move(st));
                                        if (r.consume(']')) break;
                                        if (!r.consume(',')) return false;
                                    }
                                }
                            } else {
                                if (!r.skipValue()) return false;
                            }
                            if (r.consume('}')) break;
                            if (!r.consume(',')) return false;
                        }
                    }
                    if (!fa.strokes.empty() || !fa.note.empty()) m_frames[frameNum] = std::move(fa);
                    if (r.consume('}')) break;
                    if (!r.consume(',')) return false;
                }
            }
        } else {
            if (!r.skipValue()) return false;
        }
        if (r.consume('}')) break;
        if (!r.consume(',')) return false;
    }
    return true;
}

void AnnotationStore::drawImGui(ImDrawList* dl, float x0, float y0, float x1, float y1, int frameNum,
                                float dpiScale, const AnnotStroke* activePreview) const
{
    if (!visible) return;
    const float imgScale = std::max(0.35f, (y1 - y0) / 1080.0f);
    if (const FrameAnnotation* fa = get(frameNum)) {
        for (const AnnotStroke& st : fa->strokes)
            DrawStrokeImGui(dl, x0, y0, x1, y1, st, imgScale);
    }
    if (activePreview && !activePreview->points.empty())
        DrawStrokeImGui(dl, x0, y0, x1, y1, *activePreview, imgScale);
    (void)dpiScale;
}

void AnnotationStore::rasterize(uint8_t* px, int width, int height, int channels, bool sixteenBit, int frameNum) const
{
    if (!visible || !px || width <= 0 || height <= 0 || channels < 3) return;
    const FrameAnnotation* fa = get(frameNum);
    if (!fa || fa->strokes.empty()) return;

    const float scale = std::max(0.5f, height / 1080.0f);
    for (const AnnotStroke& st : fa->strokes) {
        if (st.points.empty()) continue;
        const uint8_t r = (uint8_t)(st.color & 0xFF);
        const uint8_t g = (uint8_t)((st.color >> 8) & 0xFF);
        const uint8_t b = (uint8_t)((st.color >> 16) & 0xFF);
        const float a = ((st.color >> 24) & 0xFF) / 255.0f;
        const float rad = std::max(0.8f, st.thickness * scale * 0.5f);

        auto toX = [&](const AnnotPoint& p) { return p.x * width; };
        auto toY = [&](const AnnotPoint& p) { return p.y * height; };

        switch (st.tool) {
        case AnnotTool::Pen:
            if (st.points.size() == 1) {
                const float x = toX(st.points[0]), y = toY(st.points[0]);
                DrawSegmentRaster(px, width, height, channels, sixteenBit, x, y, x, y, rad, r, g, b, a);
            } else {
                for (size_t i = 1; i < st.points.size(); ++i)
                    DrawSegmentRaster(px, width, height, channels, sixteenBit,
                                      toX(st.points[i - 1]), toY(st.points[i - 1]),
                                      toX(st.points[i]), toY(st.points[i]), rad, r, g, b, a);
            }
            break;
        case AnnotTool::Arrow: {
            const float ax = toX(st.points.front()), ay = toY(st.points.front());
            const float bx = toX(st.points.back()), by = toY(st.points.back());
            DrawSegmentRaster(px, width, height, channels, sixteenBit, ax, ay, bx, by, rad, r, g, b, a);
            const float dx = bx - ax, dy = by - ay, len = std::hypot(dx, dy);
            if (len > 4.0f) {
                const float ux = dx / len, uy = dy / len;
                const float head = std::clamp(len * 0.25f, 12.0f * scale, 28.0f * scale);
                const float spread = head * 0.45f;
                const float basex = bx - ux * head, basey = by - uy * head;
                FillTriangleRaster(px, width, height, channels, sixteenBit,
                                   bx, by, basex - uy * spread, basey + ux * spread,
                                   basex + uy * spread, basey - ux * spread, r, g, b, a);
            }
            break;
        }
        case AnnotTool::Rect: {
            const float x0 = std::min(toX(st.points.front()), toX(st.points.back()));
            const float y0 = std::min(toY(st.points.front()), toY(st.points.back()));
            const float x1 = std::max(toX(st.points.front()), toX(st.points.back()));
            const float y1 = std::max(toY(st.points.front()), toY(st.points.back()));
            DrawSegmentRaster(px, width, height, channels, sixteenBit, x0, y0, x1, y0, rad, r, g, b, a);
            DrawSegmentRaster(px, width, height, channels, sixteenBit, x1, y0, x1, y1, rad, r, g, b, a);
            DrawSegmentRaster(px, width, height, channels, sixteenBit, x1, y1, x0, y1, rad, r, g, b, a);
            DrawSegmentRaster(px, width, height, channels, sixteenBit, x0, y1, x0, y0, rad, r, g, b, a);
            break;
        }
        case AnnotTool::Circle: {
            const float ax = toX(st.points.front()), ay = toY(st.points.front());
            const float bx = toX(st.points.back()), by = toY(st.points.back());
            const float cx = (ax + bx) * 0.5f, cy = (ay + by) * 0.5f;
            const float rx = std::fabs(bx - ax) * 0.5f, ry = std::fabs(by - ay) * 0.5f;
            if (rx > 1.0f && ry > 1.0f) {
                const int segs = 48;
                for (int i = 0; i < segs; ++i) {
                    const float t0 = 6.2831853f * i / segs;
                    const float t1 = 6.2831853f * (i + 1) / segs;
                    DrawSegmentRaster(px, width, height, channels, sixteenBit,
                                      cx + std::cos(t0) * rx, cy + std::sin(t0) * ry,
                                      cx + std::cos(t1) * rx, cy + std::sin(t1) * ry, rad, r, g, b, a);
                }
            }
            break;
        }
        default: break;
        }
    }
}
