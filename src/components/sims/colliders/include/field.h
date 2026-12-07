#pragma once

#include <array>
#include <cstdint>

// The Colliders physics, hardware-free so it runs in host tests: balls that
// bounce off the walls and each other, split on collisions, and can be
// grabbed and thrown.
namespace colliders
{

// A ball divides at most this many times; the last division eliminates it.
constexpr int kDivisions = 4;
constexpr float kSplitSpeedUp = 1.15f;  // each half is this much faster
constexpr float kMaxSpeed = 400.0f;     // pixels per second
constexpr int kImmuneMs = 600;          // a new half can't split for this long
constexpr int kGrabSlack = 8;           // a press this far outside a ball still grabs it

// Radius by generation: how many times the ball has divided so far.
constexpr int kRadius[kDivisions] = {12, 9, 7, 5};

struct Ball
{
  float x, y;    // centre, pixels
  float vx, vy;  // pixels per second
  uint8_t generation;
  uint8_t colour;   // palette index, shared by all the pieces of one ball
  uint16_t immune;  // ms left in which it can't split
  bool alive;

  int radius() const
  {
    return kRadius[generation];
  }
};

// Something that happened in the last step, for the scene to show.
struct Pop
{
  float x, y;
  uint8_t colour;
};

class Field
{
 public:
  static constexpr int kMaxBalls = 64;
  static constexpr int kMaxPops = 8;

  // An empty field of w x h pixels.
  void begin(int w, int h);

  // Adds a ball (whole, or one that has divided `generation` times already);
  // returns its index, or -1 if the field is full.
  int add(float x, float y, float vx, float vy, uint8_t colour, int generation = 0);

  // Advances by dt_ms: moves, bounces off the walls and each other, splits
  // the slower ball of each collision.
  void step(int dt_ms);

  // Picks up the ball under (x, y), if any; returns its index or -1. A held
  // ball follows drag(), can't split, and pushes the others aside.
  int grab(int x, int y);
  void drag(int x, int y);
  // Lets go: the ball keeps the speed and direction it was moved at.
  void release();
  int held() const
  {
    return held_;
  }

  int capacity() const
  {
    return kMaxBalls;
  }
  const Ball& ball(int i) const
  {
    return balls_[i];
  }
  int alive() const;
  // Balls eliminated since the last call (their last division).
  int take_pops(Pop* out, int max);

  int width() const
  {
    return w_;
  }
  int height() const
  {
    return h_;
  }

 private:
  void walls(Ball& b);
  void collide(int i, int j);
  void split(int i);
  int free_slot() const;

  std::array<Ball, kMaxBalls> balls_{};
  std::array<Pop, kMaxPops> pops_{};
  int pop_count_ = 0;
  int w_ = 0;
  int h_ = 0;
  int held_ = -1;
  float target_x_ = 0;  // where the held ball is being dragged to
  float target_y_ = 0;
  bool moved_ = false;  // dragged since the last step
  int still_ms_ = 0;    // since the last drag
};

}  // namespace colliders
