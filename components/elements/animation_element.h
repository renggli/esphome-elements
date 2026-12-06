#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <numbers>
#include <vector>

#include "color.h"
#include "element.h"

namespace esphome::elements {

class AnimationElement : public Element {
 public:
  using Element::Element;

  void set_color_scheme(const ColorScheme* color_scheme) {
    color_scheme_ = color_scheme;
  }
  void set_speed(float speed) { speed_ = speed; }

  void draw(display::Display& display, const display::Rect& bounds,
            const FrameContext& ctx) override;
  virtual void draw(display::Display& display, const display::Rect& bounds,
                    float time, const FrameContext& ctx) = 0;

  void on_show() override;

 protected:
  const ColorScheme* color_scheme_{nullptr};
  uint32_t start_time_{0};
  float speed_{1.0f};

  Color get_color_(float p) { return color_scheme_->get_color(p); }
  virtual float get_time_scale_() const { return 1.0f; }
};

class MetaballsAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "meatballs_animation"; }

  void set_count(int count) { count_ = count; }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{3};
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class PlasmaAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "plasma_animation"; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class RipplesAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "ripples_animation"; }

  void set_count(int count) { count_ = count; }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{8};
};

class SpiralAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "spiral_animation"; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class VoronoiAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "voronoi_animation"; }

  void set_count(int count) { count_ = count; }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{5};
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class InterferenceAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override {
    return "interference_animation";
  }

  void set_count(int count) { count_ = count; }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{3};
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class JuliaAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "julia_animation"; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class MatrixAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "matrix_animation"; }

  void set_density(float density) { density_ = density; }
  void set_length(float length) { length_ = length; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float length_{10.0f};
  float density_{0.5f};
  float get_time_scale_() const override { return 1.0f / 2.5f; }
};

class FireAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "fire_animation"; }

  void set_strength(float strength) { strength_ = strength; }
  void set_cooling(float cooling) { cooling_ = cooling; }

  void on_hide() override;
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float strength_{0.98f};
  float cooling_{0.02f};
  float sim_accum_{0.0f};
  std::vector<float> heat_buffer_;
  std::vector<float> next_heat_;
  float get_time_scale_() const override { return 5.0f; }
};

class TunnelAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "tunnel_animation"; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 2.0f; }
};

class WaveAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "wave_animation"; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 3.0f; }
};

class StarsAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "stars_animation"; }

  void set_density(float density) { density_ = density; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float density_{0.05f};
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

struct Vec3 {
  float x, y, z;
};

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
    points_ = points;
    num_points_ = num_points;
  }
  void set_edges(const Edge* edges, size_t num_edges) {
    edges_ = edges;
    num_edges_ = num_edges;
  }
  void set_faces(const Face* faces, const Vec3* normals, size_t num_faces) {
    faces_ = faces;
    normals_ = normals;
    num_faces_ = num_faces;
  }
  void set_face_edges(const FaceEdges* face_edges) { face_edges_ = face_edges; }
  void set_mode(SolidMode mode) { mode_ = mode; }

  void on_hide() override;
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  struct SolidScratch {
    std::vector<float> rz;
    std::vector<int> px;
    std::vector<int> py;
    std::vector<uint16_t> pz;
    std::vector<uint16_t> depth_buffer;
    std::vector<uint8_t> edge_front;
    std::vector<int> line_x;
    std::vector<int> line_y;
    std::vector<uint8_t> line_pass;
  };

  void rasterize_triangle_(display::Display& display, uint16_t* depth_buffer,
                           const display::Rect& bounds, int x0, int y0,
                           uint16_t z0, int x1, int y1, uint16_t z1, int x2,
                           int y2, uint16_t z2, bool write_color, Color color);
  void draw_line_depth_(display::Display& display, const uint16_t* depth_buffer,
                        const display::Rect& bounds, int x0, int y0,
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

class LorenzAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "lorenz_animation"; }

  void set_length(int length) { length_ = length; }
  void set_sigma(float sigma) { sigma_ = sigma; }
  void set_rho(float rho) { rho_ = rho; }
  void set_beta(float beta) { beta_ = beta; }

  void on_show() override;
  void on_hide() override;
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  void step_();

  std::deque<Vec3> points_;
  float x_{0.1f}, y_{0.0f}, z_{0.0f};
  float sim_accum_{0.0f};
  int length_{300};
  float sigma_{10.0f};
  float rho_{28.0f};
  float beta_{8.0f / 3.0f};
  float get_time_scale_() const override { return 1.0f / 10.0f; }
};

class CustomAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "custom_animation"; }

  using DrawFunction = std::function<void(
      CustomAnimationElement&, display::Display&, const display::Rect&, float)>;
  using PredicateFunction = std::function<bool(const CustomAnimationElement&)>;

  void set_draw(DrawFunction draw) { draw_ = std::move(draw); }
  void set_is_active(PredicateFunction is_active) {
    is_active_ = std::move(is_active);
  }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

  bool is_active() override;

 protected:
  DrawFunction draw_{test_draw_};
  PredicateFunction is_active_;

  static void test_draw_(CustomAnimationElement& element,
                         display::Display& display, const display::Rect& bounds,
                         float time);
};

class CausticsAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "caustics_animation"; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f; }
};

class ClockworkAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "clockwork_animation"; }

  void set_count(int count) { count_ = count; }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{3};
  float get_time_scale_() const override { return 1.0f / 3.0f; }
};

class FrizzleAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "frizzle_animation"; }

  void set_count(int count) { count_ = count; }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{6};
  float get_time_scale_() const override { return 1.0f / 2.0f; }
};

class SpectralAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "spectral_animation"; }

  void set_length(float length) { length_ = length; }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float length_{12.0f};
  float get_time_scale_() const override { return 1.0f / 3.0f; }
};

class SplatterAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "splatter_animation"; }

  void set_count(int count) { count_ = count; }
  void on_show() override;
  void on_hide() override;
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{5};
  float get_time_scale_() const override { return 1.0f / 3.0f; }
  std::vector<Color> canvas_;
  int last_baked_splat_{-1};
  uint32_t activation_seed_{0};
  void render_splat_(display::Display* display, const display::Rect& bounds,
                     int splat_id, float tau, bool to_canvas);
};

class BlackholeAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "blackhole_animation"; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 1.25f; }
};

}  // namespace esphome::elements
