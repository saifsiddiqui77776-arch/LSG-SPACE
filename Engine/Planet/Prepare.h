#pragma once
#include "Planet/Stream.h"
#include "Scene/Frame.h"

namespace lsg::planet {
inline void prepare(Stream& stream,Frame& frame,double width,double height) {
    const auto& p=frame.beacons[1];
    const auto& q=p.target.orientation;
    const Quat inverse{q.w,-q.x,-q.y,-q.z};
    frame.terrain.reset();
    if (p.target.radius<=0 || width<=0 || height<=0) return;
    const auto eye=inverse.rotate(frame.camera.position-p.target.center)*(1/p.target.radius);
    if (eye.length()<=1) return;
    const auto spin=inverse*frame.camera.orientation;
    frame.terrain=stream.update({eye,{spin.w,-spin.x,-spin.y,-spin.z},
                                 height/(2*std::tan(frame.camera.fov/2)),width/2,height/2},frame.landscape);
}
} // namespace lsg::planet
