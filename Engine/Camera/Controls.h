#pragma once
#include <array>
#include <span>
#include "Camera/Camera.h"

namespace lsg {
struct Finger { int id = -1; float x = 0, y = 0; };
struct Circle {
    float x, y, radius;
    bool contains(Finger p) const { return std::hypot(p.x-x, p.y-y) <= radius; }
};

// One coordinate system for hit-testing and drawing, including after rotation.
struct Layout {
    float width, height;
    float unit = std::min(width, height) / 16;
    Circle stick{3.2f*unit, height-3.2f*unit, 2.25f*unit};
    Circle focus{width-2.2f*unit, height-2.2f*unit, 1.22f*unit};
    Circle reset{width-2.2f*unit, height-5.2f*unit, 1.22f*unit};
    Circle speed{width-5.2f*unit, height-2.2f*unit, 1.22f*unit};
    float timeY=1.65f*unit;
    float catalogY=width<19*unit ? 4.15f*unit : 1.85f*unit;
    Circle systems{2.1f*unit,catalogY,1.12f*unit};
    Circle worlds{width-2.1f*unit,catalogY,1.12f*unit};
    enum class Time { None, Play, Slower, Readout, Faster };
    Time timeButton(Finger p) const {
        const float x=(p.x-width/2)/unit;
        if (std::abs(p.y-timeY)>unit || std::abs(x)>5.8f) return Time::None;
        if (x<-3.6f) return Time::Play;
        if (x<-1.6f) return Time::Slower;
        return x<3.6f ? Time::Readout : Time::Faster;
    }
};

struct Hud {
    float stickX = 0, stickY = 0;
    int speed = 1;
    Camera::Mode mode = Camera::Mode::Free;
    bool paused=false;
    float timeRate=1, shiftDays=0;
    int system=0, world=0;
};

class Controls {
public:
    enum class Action { None, Focus, Surface, Pick, Reset, ToggleTime, Slower, Faster, Normal, Seek, Epoch,
                        NextSystem, NextPlanet, Home };
    Hud hud;
    Finger tap;
    double speed() const { return std::array{0.35, 1.0, 3.0}[hud.speed]; }

    void cancel(Camera& camera) {
        camera.stop();
        stickId_ = buttonId_ = -1;
        hud.stickX = hud.stickY = 0;
        count_ = 0;
        tapping_ = false;
        hud.shiftDays=0;
    }

    void down(Camera& camera, Layout l, Finger p, double time) {
        if (!(l.unit > 0)) return;
        if (stickId_ < 0 && l.stick.contains(p)) {
            stickId_ = p.id;
            stick(camera, l, p);
        } else if (buttonId_ < 0 && (l.focus.contains(p) || l.reset.contains(p) || l.speed.contains(p) ||
                                      l.systems.contains(p) || (hud.system && l.worlds.contains(p)) ||
                                      l.timeButton(p)!=Layout::Time::None)) {
            buttonId_ = p.id;
            button_ = p;
            pressed_ = time;
        } else if (count_ < 2) {
            fingers_[count_++] = p;
            camera.press();
            tapping_ = count_ == 1;
            tap = p;
        }
    }

    void motion(Camera& camera, Layout l, std::span<const Finger> points) {
        const auto old = fingers_;
        for (const auto& p : points) {
            if (p.id == stickId_) stick(camera, l, p);
            if (p.id==buttonId_ && l.timeButton(button_)==Layout::Time::Readout)
                hud.shiftDays=shift(l,p);
            for (int i = 0; i < count_; ++i)
                if (fingers_[i].id == p.id) fingers_[i] = p;
        }
        if (!count_ || l.unit <= 0) return;
        const auto [a,b] = fingers_;
        const float dx = a.x-old[0].x, dy = a.y-old[0].y;
        if (count_ == 1) {
            if (tapping_ && std::hypot(a.x-tap.x,a.y-tap.y) < l.unit * 0.14f) return;
            const float gain = float(camera.pose().fov) * 1.65f / (16*l.unit);
            camera.turn((tapping_ ? a.x-tap.x : dx)*gain, (tapping_ ? a.y-tap.y : dy)*gain);
            tapping_ = false;
        } else {
            const float before = std::hypot(old[0].x-old[1].x,old[0].y-old[1].y);
            const float after = std::hypot(a.x-b.x,a.y-b.y);
            if (std::min(before, after) > l.unit * 0.25f) camera.zoom(after/before);
            const float mx = (dx + b.x-old[1].x)*0.5f, my = (dy + b.y-old[1].y)*0.5f;
            if (std::hypot(mx,my) > std::abs(after-before)*0.5f + 0.01f*l.unit)
                camera.pan(mx/l.height, my/l.height);
        }
    }

    Action up(Camera& camera, Layout l, Finger p, double time) {
        if (p.id == stickId_) {
            stickId_ = -1;
            hud.stickX = hud.stickY = 0;
            camera.move(0,0);
        } else if (p.id == buttonId_) {
            buttonId_ = -1;
            if (l.systems.contains(button_) && l.systems.contains(p))
                return time-pressed_>=.55 ? Action::Home : Action::NextSystem;
            if (hud.system && l.worlds.contains(button_) && l.worlds.contains(p)) return Action::NextPlanet;
            const auto clock=l.timeButton(button_);
            if (clock==Layout::Time::Readout) {
                hud.shiftDays=shift(l,p);
                if (hud.shiftDays!=0) return Action::Seek;
                if (l.timeButton(p)!=clock) return Action::None;
                return time-pressed_>=0.55 ? Action::Epoch : Action::Normal;
            }
            if (clock==l.timeButton(p)) {
                if (clock==Layout::Time::Play) return Action::ToggleTime;
                if (clock==Layout::Time::Slower) return Action::Slower;
                if (clock==Layout::Time::Faster) return Action::Faster;
            }
            if (l.reset.contains(button_) && l.reset.contains(p)) return Action::Reset;
            if (l.focus.contains(button_) && l.focus.contains(p))
                return time - pressed_ >= 0.55 ? Action::Surface : Action::Focus;
            if (l.speed.contains(button_) && l.speed.contains(p)) hud.speed = (hud.speed+1)%3;
        } else {
            for (int i = 0; i < count_; ++i) {
                if (p.id != fingers_[i].id) continue;
                fingers_[i] = fingers_[--count_];
                if (count_) camera.press();
                else camera.release();
                if (tapping_ && std::hypot(tap.x-p.x,tap.y-p.y) < l.unit*0.14f) return Action::Pick;
                break;
            }
        }
        return Action::None;
    }

private:
    float shift(Layout l,Finger p) const {
        const float days=(p.x-button_.x)/l.unit;
        return std::abs(days)>0.12f ? std::round(days*100)/100 : 0;
    }
    void stick(Camera& camera, Layout l, Finger p) {
        const float x = p.x-l.stick.x, y = p.y-l.stick.y;
        const float scale = std::max(std::hypot(x,y), l.stick.radius*0.72f);
        hud.stickX = x/scale;
        hud.stickY = y/scale;
        camera.move(hud.stickX, -hud.stickY);
    }
    int stickId_ = -1, buttonId_ = -1, count_ = 0;
    std::array<Finger,2> fingers_{};
    bool tapping_ = false;
    Finger button_;
    double pressed_ = 0;
};
} // namespace lsg
