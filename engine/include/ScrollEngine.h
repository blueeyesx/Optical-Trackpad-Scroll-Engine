#ifndef OPTICAL_SCROLL_ENGINE_H
#define OPTICAL_SCROLL_ENGINE_H

class ScrollEngine {
public:
    struct Config {
        float sensitivity;
        float acceleration;
        float friction;
        float maxVelocity;
        bool kineticEnabled;
        Config();
    };

    ScrollEngine();
    explicit ScrollEngine(const Config& config);
    void setConfig(const Config& config);
    const Config& config() const;
    float update(float movement, float deltaSeconds);
    float updateKinetic(float deltaSeconds);
    void reset();
    float velocity() const;

private:
    Config config_;
    float velocity_;
};

#endif
