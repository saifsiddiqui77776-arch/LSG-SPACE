#pragma once
#include <numbers>
#include "Camera/LookController.h"
#include "Scene/Transform.h"

namespace lsg {
struct CameraPose {
    Vec3d position{};
    Quat orientation{};
    double fov = 1.05;

    Vec3d toView(Vec3d point) const {
        const auto& q = orientation;
        return Quat{q.w,-q.x,-q.y,-q.z}.rotate(point - position);
    }
};

struct Target { Vec3d center; double radius; Quat orientation{}; };

class Camera {
public:
    enum class Mode { Free, Focus, Orbit, Surface };
    Mode mode() const { return mode_; }
    CameraPose pose() const { return {position_, orientation(), fov_}; }
    void reset() { *this = Camera{}; }
    void stop() {
        look_.release();
        look_.stop();
        stick_ = velocity_ = pendingPan_ = {};
        desiredFov_ = fov_;
    }
    void press() { look_.press(); }
    void release() { look_.release(); }
    void turn(float x, float y) {
        if (mode_ == Mode::Focus) {
            freeFly();
            look_.press();
        }
        if (mode_ == Mode::Surface && y != 0) leveling_ = false;
        look_.drag(x, y);
    }
    void zoom(double ratio) {
        if (ratio > 0 && std::isfinite(ratio))
            desiredFov_ = std::clamp(desiredFov_ / ratio, 0.2, 1.65);
    }
    // Input in fractions of the viewport height, positive Y down.
    void pan(double x, double y) {
        if (mode_ == Mode::Orbit || mode_ == Mode::Focus) freeFly();
        pendingPan_ = pendingPan_ + Vec3d{-x, y, 0} * (16 * std::tan(fov_ / 2));
    }
    void move(double right, double forward) { stick_ = {right, 0, -forward}; }
    void freeFly() {
        stop();
        mode_ = Mode::Free;
    }
    bool focus(Target target,double approach = 0) {
        const Vec3d delta = target.center - position_;
        const double distance = delta.length();
        if (!std::isfinite(distance) || !std::isfinite(target.radius) || target.radius <= 0 ||
            distance < target.radius) return false;
        stop();
        center_ = target.center;
        body_ = target.orientation;
        distance_ = distance;
        approach_ = approach>0 ? std::min(distance,approach) : distance;
        mode_ = Mode::Focus;
        return true;
    }

    // Walk a spherical reference surface at a fixed eye height. Rotate the
    // tangent frame with each arc so there is no pole singularity.
    bool surface() {
        if (mode_ != Mode::Orbit) return false;
        stop();
        basis_ = orientation() * Quat::fromAxisAngle({1,0,0}, halfPi);
        look_ = {};
        look_.pitch = float(halfPi);
        leveling_ = true;
        mode_ = Mode::Surface;
        return true;
    }

    void update(double dt, const Target* target = nullptr, double speed = 1) {
        if (dt < 0 || !std::isfinite(dt)) return;
        dt = std::min(0.1, dt);
        if (mode_ != Mode::Free) {
            if (!target || !(target->radius > 0) || !std::isfinite(target->radius) ||
                !std::isfinite(target->center.length())) freeFly();
            else {
                position_ = position_ + (target->center - center_);
                center_ = target->center;
                if (mode_==Mode::Surface) {
                    // Carry the entire tangent frame with the rotating ground.
                    const Quat inverse{body_.w,-body_.x,-body_.y,-body_.z};
                    Transform next{{},target->orientation*inverse*basis_};
                    if (next.normalize()) basis_=next.rotation;
                    position_=center_+basis_.rotate({0,distance_,0});
                }
                body_=target->orientation;
            }
        }
        if (dt==0) return;
        const double blend = -std::expm1(-10 * dt);
        fov_ += (desiredFov_ - fov_) * blend;
        look_.update(float(dt));
        // Exact integral of exponentially damped velocity for a constant input.
        const auto desired = stick_ * (speed * (mode_ == Mode::Surface ? target->radius * 0.6 : 4));
        const auto step = desired * dt + (velocity_ - desired) * (blend / 10) + pendingPan_;
        velocity_ = velocity_ + (desired - velocity_) * blend;
        pendingPan_ = {};
        if (mode_ == Mode::Free) {
            position_ = position_ + orientation().rotate(step);
            return;
        }
        if (mode_ == Mode::Focus) {
            const auto q = basis_;
            const auto dir = Quat{q.w,-q.x,-q.y,-q.z}.rotate(center_ - position_);
            const double yaw = std::atan2(dir.x, -dir.z);
            const double pitch = std::atan2(-dir.y, std::hypot(dir.x, dir.z));
            const double dx = std::remainder(yaw - look_.yaw, 4 * halfPi);
            const double dy = pitch - look_.pitch;
            look_.yaw += float(dx * blend);
            look_.pitch += float(dy * blend);
            if (distance_>approach_) {
                const double previous=distance_;
                distance_ += (approach_-distance_)*(-std::expm1(-7.5*dt));
                position_=center_+(position_-center_)*(distance_/previous);
            }
            if (std::abs(dx) + std::abs(dy) > 0.001 || distance_>approach_+0.001*target->radius) return;
            distance_=approach_;
            look_.yaw = float(yaw);
            look_.pitch = float(pitch);
            mode_ = Mode::Orbit;
        }
        if (mode_ == Mode::Orbit) {
            look_.yaw = std::remainder(look_.yaw + float(step.x / distance_), float(4 * halfPi));
            distance_ = std::max(target->radius * 1.15, distance_ + step.z);
            position_ = center_ + orientation().rotate({0,0,distance_});
        } else {
            const double clearance = target->radius * 1.08;
            distance_ = std::max(clearance, distance_ + (clearance - distance_) * blend);
            if (leveling_) {
                look_.pitch *= float(1 - blend);
                leveling_ = std::abs(look_.pitch) > 0.001;
            }
            const Vec3d walk = heading().rotate({step.x, 0, step.z - step.y});
            const Vec3d normal = basis_.rotate({0,1,0});
            Transform frame{{}, Quat::fromAxisAngle(normal.cross(walk), walk.length()/distance_) * basis_};
            if (frame.normalize()) basis_ = frame.rotation;
            position_ = center_ + basis_.rotate({0,distance_,0});
        }
    }

private:
    static constexpr double halfPi = std::numbers::pi / 2;
    Quat heading() const { return basis_ * Quat::fromAxisAngle({0,1,0}, -look_.yaw); }
    Quat orientation() const { return heading() * Quat::fromAxisAngle({1,0,0}, -look_.pitch); }
    Mode mode_ = Mode::Free;
    LookController look_;
    Quat basis_{}, body_{};
    Vec3d position_{}, center_{}, stick_{}, velocity_{}, pendingPan_{};
    double distance_ = 0, approach_ = 0, fov_ = 1.05, desiredFov_ = 1.05;
    bool leveling_ = false;
};
} // namespace lsg
