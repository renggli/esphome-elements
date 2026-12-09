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
    auto guard = lock_component_();
    points_ = points;
    num_points_ = num_points;
  }
  void set_edges(const Edge* edges, size_t num_edges) {
    auto guard = lock_component_();
    edges_ = edges;
    num_edges_ = num_edges;
  }
  void set_faces(const Face* faces, const Vec3* normals, size_t num_faces) {
    auto guard = lock_component_();
    faces_ = faces;
    normals_ = normals;
    num_faces_ = num_faces;
  }
  void set_face_edges(const FaceEdges* face_edges) {
    auto guard = lock_component_();
    face_edges_ = face_edges;
  }
  void set_mode(SolidMode mode) {
    auto guard = lock_component_();
    mode_ = mode;
  }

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
    RAMBuffer<int> line_x;
    RAMBuffer<int> line_y;
    RAMBuffer<uint8_t> line_pass;
  };

  void rasterize_triangle_(Canvas& canvas, uint16_t* depth_buffer,
                           const AnimationViewport& vp, int x0, int y0,
                           uint16_t z0, int x1, int y1, uint16_t z1, int x2,
                           int y2, uint16_t z2, bool write_color, Color color);
  void draw_line_depth_(SolidScratch& scratch, Canvas& canvas,
                        const uint16_t* depth_buffer,
                        const AnimationViewport& vp, int x0, int y0,
                        uint16_t z0, int x1, int y1, uint16_t z1, uint16_t bias,
                        Color color);

  const Vec3* points_{nullptr};
  size_t num_points_{0};
  const Edge* edges_{nullptr};
  size_t num_edges_{0};
  const Face* faces_{nullptr};
  const Vec3* normals_{nullptr};
  const FaceEdges* face_edges_{nullptr};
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

}  // namespace esphome::elements
