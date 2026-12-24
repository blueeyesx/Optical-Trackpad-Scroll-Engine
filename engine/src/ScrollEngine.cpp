#include "ScrollEngine.h"
#include <cmath>

ScrollEngine::Config::Config()
    : sensitivity(1.0f), acceleration(1.0f), friction(8.0f),
      maxVelocity(2400.0f), kineticEnabled(true) {}

ScrollEngine::ScrollEngine() : config_(), velocity_(0.0f) {}
ScrollEngine::ScrollEngine(const Config& config)
    : config_(config), velocity_(0.0f) {}

void ScrollEngine::setConfig(const Config& config) { config_ = config; }
const ScrollEngine::Config& ScrollEngine::config() const { return config_; }

float ScrollEngine::update(float movement, float deltaSeconds) {
    if (deltaSeconds <= 0.0f) return 0.0f;
    const float scaled = movement * config_.sensitivity;
    const float targetVelocity = scaled / deltaSeconds;
    const float blend = config_.acceleration * deltaSeconds;
    const float boundedBlend = blend > 1.0f ? 1.0f : blend;
    velocity_ += (targetVelocity - velocity_) * boundedBlend;
    if (velocity_ > config_.maxVelocity) velocity_ = config_.maxVelocity;
    if (velocity_ < -config_.maxVelocity) velocity_ = -config_.maxVelocity;
    return scaled;
}

float ScrollEngine::updateKinetic(float deltaSeconds) {
    if (!config_.kineticEnabled || deltaSeconds <= 0.0f) {
        velocity_ = 0.0f;
        return 0.0f;
    }
    velocity_ *= std::exp(-config_.friction * deltaSeconds);
    if (std::fabs(velocity_) < 1.0f) {
        velocity_ = 0.0f;
        return 0.0f;
    }
    return velocity_ * deltaSeconds;
}

void ScrollEngine::reset() { velocity_ = 0.0f; }
float ScrollEngine::velocity() const { return velocity_; }
