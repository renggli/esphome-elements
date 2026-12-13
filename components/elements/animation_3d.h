#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "animation_element.h"

namespace esphome::elements {

struct Edge {
  uint8_t a, b;
};

struct Face {
  uint8_t a, b, c;
};

struct FaceEdges {
  uint16_t a, b, c;
};

inline constexpr uint16_t NO_EDGE = 0xFFFF;

// 3D solid animation rendering mode:
// - WIRE: Wireframe rendering showing all edges without occlusion
// (transparent).
// - HIDDEN: Wireframe rendering with occluded/back edges hidden behind front
// faces.
// - SOLID: Solid filled faces with directional lighting mapped to the color
// palette.
enum class SolidMode : uint8_t {
  WIRE,
  HIDDEN,
  SOLID,
};

class SolidAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "solid_animation"; }

  void set_points(const Vec3* points, size_t num_points) {
    with_lock_([&] {
      points_ = points;
      num_points_ = num_points;
    });
  }
  void set_edges(const Edge* edges, size_t num_edges) {
    with_lock_([&] {
      edges_ = edges;
      num_edges_ = num_edges;
    });
  }
  void set_faces(const Face* faces, const Vec3* normals, size_t num_faces) {
    with_lock_([&] {
      faces_ = faces;
      normals_ = normals;
      num_faces_ = num_faces;
      face_edges_ = nullptr;
      num_face_edges_ = 0;
    });
  }
  void set_face_edges(const FaceEdges* face_edges, size_t num_face_edges) {
    with_lock_([&] {
      face_edges_ = face_edges;
      num_face_edges_ = face_edges != nullptr ? num_face_edges : 0;
    });
  }
  void set_face_edges(const FaceEdges* face_edges) {
    with_lock_([&] {
      face_edges_ = face_edges;
      num_face_edges_ = face_edges != nullptr ? num_faces_ : 0;
    });
  }
  void set_mode(SolidMode mode) { set_locked_(mode_, mode); }

  void on_hide() override;
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  struct SolidScratch {
    struct EdgeDrawItem {
      float depth;
      uint16_t index;
    };
    RAMBuffer<float> rz;
    RAMBuffer<float> fx;
    RAMBuffer<float> fy;
    RAMBuffer<int> px;
    RAMBuffer<int> py;
    RAMBuffer<uint16_t> pz;
    RAMBuffer<uint16_t> depth_buffer;
    RAMBuffer<uint8_t> edge_front;
    RAMBuffer<float> edge_intensity;
    RAMBuffer<EdgeDrawItem> visible_edges;
  };

  void rasterize_triangle_(Canvas& canvas, uint16_t* depth_buffer,
                           const AnimationViewport& vp, int x0, int y0,
                           uint16_t z0, int x1, int y1, uint16_t z1, int x2,
                           int y2, uint16_t z2, bool write_color, Color color);
  void draw_line_depth_(Canvas& canvas, const uint16_t* depth_buffer,
                        const AnimationViewport& vp, float x0, float y0,
                        uint16_t z0, float x1, float y1, uint16_t z1,
                        uint16_t bias, Color color);

  const Vec3* points_{nullptr};
  size_t num_points_{0};
  const Edge* edges_{nullptr};
  size_t num_edges_{0};
  const Face* faces_{nullptr};
  const Vec3* normals_{nullptr};
  const FaceEdges* face_edges_{nullptr};
  size_t num_face_edges_{0};
  size_t num_faces_{0};
  SolidMode mode_{SolidMode::WIRE};
  std::unique_ptr<SolidScratch> scratch_;
  float get_time_scale_() const override { return 1.0f / 8.0f; }
};

class BlackholeAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "blackhole_animation"; }

  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 1.25f; }
};

/// Returns interpolation factor `t in [0, 1]` where linear segment `(pos_y ->
/// next_y)` crosses `y = 0`, guarded against exact zero denominator.
inline float blackhole_disk_crossing_t(float pos_y, float next_y) {
  const float denom = next_y - pos_y;
  if (denom == 0.0f) return 0.0f;
  return std::clamp(-pos_y / denom, 0.0f, 1.0f);
}

}  // namespace esphome::elements
