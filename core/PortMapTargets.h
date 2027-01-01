#pragma once

#include "core/FaderScale.h"
#include "core/Mapping.h"
#include "core/ports/IMixer.h"
#include "core/ports/ISession.h"
#include "core/ports/ITracks.h"
#include "core/ports/ITransport.h"

// Os alvos do mapa sobre as portas do motor.
namespace daw {
class PortMapTargets : public IMapTargets {
public:
    PortMapTargets(ITransport& transport, ITracks& tracks, IMixer& mixer, ISession& session)
        : transport_(transport), tracks_(tracks), mixer_(mixer), session_(session)
    {
    }

    std::optional<double> value(const Target& target) override
    {
        const auto track = trackAt(target.first);
        if (!track) {
            return std::nullopt;
        }
        if (target.kind == TargetKind::volume) {
            // O topo da régua é 98%: o curso inteiro do controle vai até ele.
            return rulerPosition(track->gain.value()) / rulerPosition(6.0);
        }
        return (track->pan.value() + 1.0) / 2.0;
    }

    Status set(const Target& target, double value) override
    {
        const auto track = trackAt(target.first);
        if (!track) {
            return success();
        }
        // continuing: o giro do botão não enche o desfazer.
        if (target.kind == TargetKind::volume) {
            const auto gain = GainDb::from(rulerDb(value * rulerPosition(6.0)));
            return gain ? mixer_.setGain(track->id, *gain, true) : success();
        }
        const auto pan = Pan::from(std::clamp(value * 2.0 - 1.0, -1.0, 1.0));
        return pan ? mixer_.setPan(track->id, *pan, true) : success();
    }

    Status trigger(const Target& target) override
    {
        switch (target.kind) {
            case TargetKind::play: return stopped() ? transport_.play() : transport_.stop();
            case TargetKind::stop: return transport_.stop();
            case TargetKind::record: return recording() ? transport_.stop() : transport_.record();
            case TargetKind::metronome: {
                const auto on = transport_.metronome();
                return on.ok() ? transport_.setMetronome(!on.value()) : Status{on.error()};
            }
            case TargetKind::loop: {
                const auto loop = transport_.loop();
                return loop.ok() ? transport_.setLoopEnabled(!loop.value().enabled) : Status{loop.error()};
            }
            case TargetKind::stopAll: return session_.stopAll();
            case TargetKind::nextScene: return session_.launchSelectedScene();
            case TargetKind::scene: return session_.launchScene(target.first - 1);
            default: break;
        }
        const auto track = trackAt(target.first);
        if (!track) {
            return success();
        }
        switch (target.kind) {
            case TargetKind::clip: return session_.launchClip(track->id, target.second - 1);
            case TargetKind::stopTrack: return session_.stopTrack(track->id);
            case TargetKind::mute: return mixer_.setMute(track->id, !track->mute);
            case TargetKind::solo: return mixer_.setSolo(track->id, !track->solo);
            case TargetKind::arm: return tracks_.arm(track->id, !track->armed);
            default: return success();
        }
    }

private:
    std::optional<TrackInfo> trackAt(int position) const
    {
        const auto list = tracks_.list();
        if (!list.ok() || position < 1 || static_cast<std::size_t>(position) > list.value().size()) {
            return std::nullopt;
        }
        return list.value()[static_cast<std::size_t>(position - 1)];
    }

    bool stateIs(TransportState wanted) const
    {
        const auto state = transport_.state();
        return state.ok() && state.value() == wanted;
    }
    bool stopped() const { return stateIs(TransportState::stopped); }
    bool recording() const { return stateIs(TransportState::recording); }

    ITransport& transport_;
    ITracks& tracks_;
    IMixer& mixer_;
    ISession& session_;
};
}  // namespace daw
