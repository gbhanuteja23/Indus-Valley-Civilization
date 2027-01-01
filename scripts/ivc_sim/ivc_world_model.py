#!/usr/bin/env python3
"""Zero-Copy nanobind PyTorch Harappan Crowd-Flow & Bullock-Cart Logistics Policy (Phase 4).

Connects directly to `rt_sim_core::IvcMohenjoDaroEnv` via `_rt_core.IvcMohenjoDaroSim` zero-copy
float32 views (`torch.from_numpy`), trains the Harappan bullock-cart logistics & crowd-avoidance
policy + dynamics predictor across Dawn / Midday / Dusk schedules, exports
`assets/ivc/models/ivc_logistics_policy.onnx` (opset 17) for C++ `rt::OnnxPolicyRunner`,
runs continuous 10-minute Jolt hinge-constraint stability verification, and optionally streams
live `/World/DynamicAgents/*` poses over UDP `StateBridgeClient` to RealityTransformer Studio.
"""

from __future__ import annotations

import argparse
import json
import math
from pathlib import Path
import sys
import time

import numpy as np
import torch
import torch.nn as nn

ROOT = Path(__file__).resolve().parents[2]
PYTHON_PKG_ROOT = ROOT / "python"
if str(PYTHON_PKG_ROOT) not in sys.path:
    sys.path.insert(0, str(PYTHON_PKG_ROOT))

from rt_wm import _rt_core  # type: ignore[attr-defined]
from rt_wm.usd.state_bridge import PrimState, StateBridgeClient

OBS_DIM = 130  # 2 solar sin/cos + 44 street-node crowd densities + 14 carts x 6
ACT_DIM = 28   # 14 carts x (throttle_bias, steer_bias) in [-1, +1]
NUM_CARTS = 14
NUM_WHEELS = 28
NUM_CITIZENS = 220
NUM_STREET_NODES = 44


class HarappanLogisticsPolicyNet(nn.Module):
    """Compact MLP policy mapping [B, 130] solar/crowd/cart state -> [B, 28] cart throttle/steer adjustments."""

    def __init__(self, obs_dim: int = OBS_DIM, act_dim: int = ACT_DIM, hidden: int = 128) -> None:
        super().__init__()
        self.net = nn.Sequential(
            nn.Linear(obs_dim, hidden),
            nn.SiLU(),
            nn.LayerNorm(hidden),
            nn.Linear(hidden, hidden),
            nn.SiLU(),
            nn.Linear(hidden, act_dim),
            nn.Tanh(),
        )

    def forward(self, state: torch.Tensor) -> torch.Tensor:
        return self.net(state)


class HarappanCrowdDynamicsModel(nn.Module):
    """3-head ensemble world model predicting next 130-D urban logistics & crowd-density observation.

    Exports exact tensor signature required by C++ `rt::OnnxWorldModelRunner`:
      inputs:  ["state", "action"]
      outputs: ["next_state_mean", "next_state_epistemic_std", "pred_reward", "pred_done_prob"]
    """

    def __init__(self, obs_dim: int = OBS_DIM, act_dim: int = ACT_DIM, hidden: int = 192) -> None:
        super().__init__()
        in_dim = obs_dim + act_dim
        self.head0 = nn.Sequential(
            nn.Linear(in_dim, hidden),
            nn.SiLU(),
            nn.LayerNorm(hidden),
            nn.Linear(hidden, hidden),
            nn.SiLU(),
            nn.Linear(hidden, obs_dim),
        )
        self.head1 = nn.Sequential(
            nn.Linear(in_dim, hidden),
            nn.SiLU(),
            nn.LayerNorm(hidden),
            nn.Linear(hidden, hidden),
            nn.SiLU(),
            nn.Linear(hidden, obs_dim),
        )
        self.head2 = nn.Sequential(
            nn.Linear(in_dim, hidden),
            nn.SiLU(),
            nn.LayerNorm(hidden),
            nn.Linear(hidden, hidden),
            nn.SiLU(),
            nn.Linear(hidden, obs_dim),
        )
        self.reward_head = nn.Sequential(
            nn.Linear(in_dim, hidden // 2),
            nn.SiLU(),
            nn.Linear(hidden // 2, 1),
        )

    def forward_ensemble(
        self, state: torch.Tensor, action: torch.Tensor
    ) -> tuple[torch.Tensor, torch.Tensor, torch.Tensor, torch.Tensor]:
        sa = torch.cat([state, action], dim=-1)
        p0 = state + self.head0(sa)
        p1 = state + self.head1(sa)
        p2 = state + self.head2(sa)
        rew = self.reward_head(sa)
        return p0, p1, p2, rew

    def forward(
        self, state: torch.Tensor, action: torch.Tensor
    ) -> tuple[torch.Tensor, torch.Tensor, torch.Tensor, torch.Tensor]:
        p0, p1, p2, rew = self.forward_ensemble(state, action)
        mean = (p0 + p1 + p2) * (1.0 / 3.0)
        var = ((p0 - mean) ** 2 + (p1 - mean) ** 2 + (p2 - mean) ** 2) * (1.0 / 3.0)
        epi_std = torch.sqrt(var + 1e-6)
        done_prob = torch.zeros_like(rew)
        return mean, epi_std, rew, done_prob


def _road_corridor_signed_offset(x: float, z: float, fx: float, fz: float) -> tuple[float, float]:
    """Return (lateral_error_from_avenue_center_m, inward_steer_correction) for 9.0m avenues.

    Note: In C++ IvcMohenjoDaroEnv, +ext_str adds +Y yaw torque which rotates fwd (+Z) toward local +X
    where local_x = (-fz, +fx) in world XZ (Wait: at yaw=0, fwd=(0, +1) and quat_rotate(I, +X)=(+1, 0),
    so local_x = (+fz, -fx)! Check: when fwd=(0,+1), (+fz, -fx)=(+1, 0); when fwd=(+1, 0) [yaw=+90 deg],
    (+fz, -fx)=(0, -1), matching quat_rotate(Ry(90), (1,0,0)) = (0, 0, -1)!).
    """
    avenues_x = (-18.0, 46.0, 122.0, 198.0)
    corr_x = x
    corr_z = 0.0
    min_err = abs(z)
    for ax in avenues_x:
        dx_ns = abs(x - ax)
        if dx_ns < min_err:
            min_err = dx_ns
            corr_x = ax
            corr_z = z

    if min_err <= 2.05:
        return min_err, 0.0

    local_xx = fz
    local_xz = -fx
    to_cx = corr_x - x
    to_cz = corr_z - z
    pull = (to_cx * local_xx + to_cz * local_xz) / max(min_err, 1e-3)
    return min_err, max(-0.85, min(0.85, pull * 0.65))


def compute_crowd_aware_target_actions(
    street_nodes_t: torch.Tensor,
    cart_states_t: torch.Tensor,
    citizen_states_t: torch.Tensor,
    solar_hour: float,
) -> torch.Tensor:
    """Compute teacher cart throttle/steer refinements with full pedestrian braking & road-edge confinement."""
    actions = torch.zeros((NUM_CARTS, 2), dtype=torch.float32)
    cart_pos_xz = cart_states_t[:, [0, 2]]  # (14, 2)
    q = cart_states_t[:, 3:7]               # visual quat (qx, qy, qz, qw); travel forward is -Z of visual!

    qx, qy, qz, qw = q[:, 0], q[:, 1], q[:, 2], q[:, 3]
    fwd_x = -2.0 * (qx * qz + qw * qy)
    fwd_z = -(1.0 - 2.0 * (qx * qx + qy * qy))
    fwd_norm = torch.clamp(torch.sqrt(fwd_x * fwd_x + fwd_z * fwd_z), min=1e-4)
    fwd_x = fwd_x / fwd_norm
    fwd_z = fwd_z / fwd_norm
    # local_x = (+fwd_z, -fwd_x); +steer turns fwd toward +local_x in C++ IvcMohenjoDaroEnv
    right_x = fwd_z
    right_z = -fwd_x

    cit_xz = citizen_states_t[:, [0, 2]]  # (220, 2)
    is_active_trade = 1.0 if (6.0 <= solar_hour <= 18.0) else 0.30

    for ci in range(NUM_CARTS):
        cx = float(cart_pos_xz[ci, 0].item())
        cz = float(cart_pos_xz[ci, 1].item())
        fx_i = float(fwd_x[ci].item())
        fz_i = float(fwd_z[ci].item())

        rel = cit_xz - cart_pos_xz[ci].unsqueeze(0)  # (220, 2)
        ahead = rel[:, 0] * fwd_x[ci] + rel[:, 1] * fwd_z[ci]
        lat = rel[:, 0] * right_x[ci] + rel[:, 1] * right_z[ci]

        _, curb_steer = _road_corridor_signed_offset(cx, cz, fx_i, fz_i)

        # Immediate Cart + Draft-Pole + Zebu forward safety capsule [0.2 .. 6.4 m] x [-1.55 .. +1.55 m]
        in_brake_box = (ahead > 0.2) & (ahead < 6.4) & (torch.abs(lat) < 1.55)
        in_corridor = (ahead > 0.5) & (ahead < 11.5) & (torch.abs(lat) < 3.1)

        if torch.any(in_brake_box):
            min_ahead = float(torch.min(ahead[in_brake_box]).item())
            mean_lat = float(torch.mean(lat[in_brake_box]).item())
            # Full stop (-1.0) when citizen is within Zebu horn clearance (< 5.2 m ahead)
            thr = -1.0 if min_ahead < 5.2 else max(-1.0, (min_ahead - 6.4) / 1.2)
            steer = (-0.28 if mean_lat >= 0.0 else +0.28) if abs(curb_steer) < 1e-3 else curb_steer
        elif torch.any(in_corridor):
            min_ahead = float(torch.min(ahead[in_corridor]).item())
            mean_lat = float(torch.mean(lat[in_corridor]).item())
            thr = max(-0.85, min(0.30, (min_ahead - 7.2) / 4.3))
            steer = (-0.32 if mean_lat >= 0.0 else +0.32) if abs(curb_steer) < 1e-3 else curb_steer
        else:
            node_rel = street_nodes_t[:, :2] - cart_pos_xz[ci].unsqueeze(0)
            nearest_idx = int(torch.argmin(torch.sum(node_rel * node_rel, dim=-1)).item())
            local_crowd = float(street_nodes_t[nearest_idx, 2].item())
            thr = (0.40 if local_crowd < 2.2 else -0.20) * is_active_trade
            steer = curb_steer

        actions[ci, 0] = thr
        actions[ci, 1] = steer

    return actions.reshape(-1)


def verify_zero_copy_views(sim: _rt_core.IvcMohenjoDaroSim) -> dict[str, tuple[int, ...]]:
    """Verify nanobind ndarray -> torch.from_numpy shares exact C++ memory without copying."""
    obs_np = np.asarray(sim.obs_view())
    nodes_np = np.asarray(sim.street_nodes_view())
    carts_np = np.asarray(sim.cart_states_view())
    wheels_np = np.asarray(sim.wheel_poses_view())
    zebus_np = np.asarray(sim.zebu_poses_view())
    citizens_np = np.asarray(sim.citizen_states_view())

    obs_t = torch.from_numpy(obs_np)
    nodes_t = torch.from_numpy(nodes_np)
    carts_t = torch.from_numpy(carts_np)
    citizens_t = torch.from_numpy(citizens_np)

    assert obs_t.data_ptr() == obs_np.__array_interface__["data"][0], "obs_view must be zero-copy"
    assert nodes_t.data_ptr() == nodes_np.__array_interface__["data"][0], "street_nodes_view must be zero-copy"
    assert carts_t.data_ptr() == carts_np.__array_interface__["data"][0], "cart_states_view must be zero-copy"
    assert citizens_t.data_ptr() == citizens_np.__array_interface__["data"][0], "citizen_states_view must be zero-copy"

    # Step once in C++ and confirm Python tensor memory updates in-place with zero allocation
    prev_z = float(carts_t[0, 2].item())
    sim.step_autopilot(5)
    new_z = float(carts_t[0, 2].item())
    assert abs(new_z - prev_z) > 1e-5, "Zero-copy cart tensor did not update in-place after C++ step!"

    return {
        "obs": tuple(obs_t.shape),
        "street_nodes": tuple(nodes_t.shape),
        "carts": tuple(carts_t.shape),
        "wheels": tuple(wheels_np.shape),
        "zebus": tuple(zebus_np.shape),
        "citizens": tuple(citizens_t.shape),
    }


def train_and_export_policy(
    onnx_out: Path,
    wm_onnx_out: Path,
    ckpt_out: Path,
    epochs: int = 55,
    steps_per_phase: int = 750,
) -> tuple[HarappanLogisticsPolicyNet, dict]:
    """Collect Dawn/Midday/Dusk/Night zero-copy rollouts, train PyTorch policy & 3-head world model, and export ONNX."""
    torch.manual_seed(2500)
    sim = _rt_core.IvcMohenjoDaroSim(_rt_core.PhysicsRegimeConfig.make_high_fidelity(False))
    shapes = verify_zero_copy_views(sim)

    obs_t = torch.from_numpy(np.asarray(sim.obs_view()))
    nodes_t = torch.from_numpy(np.asarray(sim.street_nodes_view()))
    carts_t = torch.from_numpy(np.asarray(sim.cart_states_view()))
    citizens_t = torch.from_numpy(np.asarray(sim.citizen_states_view()))

    states_buf: list[torch.Tensor] = []
    actions_buf: list[torch.Tensor] = []
    next_states_buf: list[torch.Tensor] = []
    rewards_buf: list[float] = []

    # Sample across Dawn (06:30), Midday (12:30), Dusk (17:45), and Lunar Night (20:30)
    schedule_phases = [
        ("dawn_wells_great_bath", 6.50, 2501),
        ("midday_avenue_trade_granary", 12.50, 2502),
        ("dusk_courtyard_return", 17.75, 2503),
        ("lunar_night_watch", 20.30, 2504),
    ]
    phase_role_summary: dict[str, dict[str, int]] = {}

    for phase_name, start_hour, seed in schedule_phases:
        sim.reset(seed)
        sim.solar_hour = start_hour
        sim.set_auto_advance_solar(True)

        for _ in range(steps_per_phase):
            s_cur = obs_t.clone()
            act_target = compute_crowd_aware_target_actions(nodes_t, carts_t, citizens_t, sim.solar_hour)
            rew = float(sim.step(act_target.numpy()))
            s_nxt = obs_t.clone()

            states_buf.append(s_cur)
            actions_buf.append(act_target)
            next_states_buf.append(s_nxt)
            rewards_buf.append(rew)

        roles = citizens_t[:, 5].round().to(torch.int64)
        phase_role_summary[phase_name] = {
            "dawn_wells_bath": int((roles == 0).sum().item()),
            "midday_trade": int((roles == 1).sum().item()),
            "dusk_home": int((roles == 2).sum().item()),
        }

    S = torch.stack(states_buf, dim=0)
    A = torch.stack(actions_buf, dim=0)
    S_next = torch.stack(next_states_buf, dim=0)
    R = torch.tensor(rewards_buf, dtype=torch.float32).unsqueeze(-1)

    policy = HarappanLogisticsPolicyNet()
    dynamics = HarappanCrowdDynamicsModel()
    opt = torch.optim.AdamW(
        list(policy.parameters()) + list(dynamics.parameters()),
        lr=2.5e-3,
        weight_decay=1e-4,
    )

    batch_size = 128
    n_samples = S.shape[0]
    final_pol_loss = 0.0
    final_dyn_loss = 0.0

    for _ in range(epochs):
        perm = torch.randperm(n_samples)
        ep_pol = 0.0
        ep_dyn = 0.0
        batches = 0
        for start in range(0, n_samples, batch_size):
            idx = perm[start : start + batch_size]
            sb, ab, snb, rb = S[idx], A[idx], S_next[idx], R[idx]

            pred_a = policy(sb)
            # Train each ensemble head on a bootstrap mask for calibrated epistemic uncertainty
            p0, p1, p2, pred_r = dynamics.forward_ensemble(sb, ab)
            m0 = (torch.rand((sb.shape[0], 1)) > 0.15).float()
            m1 = (torch.rand((sb.shape[0], 1)) > 0.15).float()
            m2 = (torch.rand((sb.shape[0], 1)) > 0.15).float()
            loss_dyn = (
                torch.mean(m0 * (p0 - snb) ** 2)
                + torch.mean(m1 * (p1 - snb) ** 2)
                + torch.mean(m2 * (p2 - snb) ** 2)
            ) / 2.55 + 0.25 * torch.mean((pred_r - rb) ** 2)

            loss_pol = torch.mean((pred_a - ab) ** 2)
            loss = loss_pol + 0.5 * loss_dyn

            opt.zero_grad()
            loss.backward()
            opt.step()

            ep_pol += float(loss_pol.item())
            ep_dyn += float(loss_dyn.item())
            batches += 1
        final_pol_loss = ep_pol / max(1, batches)
        final_dyn_loss = ep_dyn / max(1, batches)

    policy.eval()
    dynamics.eval()

    onnx_out.parent.mkdir(parents=True, exist_ok=True)
    wm_onnx_out.parent.mkdir(parents=True, exist_ok=True)
    ckpt_out.parent.mkdir(parents=True, exist_ok=True)
    torch.save(
        {
            "policy_state_dict": policy.state_dict(),
            "dynamics_state_dict": dynamics.state_dict(),
            "obs_dim": OBS_DIM,
            "act_dim": ACT_DIM,
        },
        ckpt_out,
    )

    dummy_state = torch.zeros((1, OBS_DIM), dtype=torch.float32)
    dummy_action = torch.zeros((1, ACT_DIM), dtype=torch.float32)
    torch.onnx.export(
        policy,
        dummy_state,
        str(onnx_out),
        input_names=["state"],
        output_names=["action"],
        dynamic_axes={"state": {0: "batch"}, "action": {0: "batch"}},
        opset_version=17,
        dynamo=False,
    )
    torch.onnx.export(
        dynamics,
        (dummy_state, dummy_action),
        str(wm_onnx_out),
        input_names=["state", "action"],
        output_names=[
            "next_state_mean",
            "next_state_epistemic_std",
            "pred_reward",
            "pred_done_prob",
        ],
        dynamic_axes={
            "state": {0: "batch"},
            "action": {0: "batch"},
            "next_state_mean": {0: "batch"},
            "next_state_epistemic_std": {0: "batch"},
            "pred_reward": {0: "batch"},
            "pred_done_prob": {0: "batch"},
        },
        opset_version=17,
        dynamo=False,
    )

    metrics = {
        "zero_copy_tensor_shapes": {k: list(v) for k, v in shapes.items()},
        "dataset_transitions": int(n_samples),
        "policy_mse": round(final_pol_loss, 6),
        "dynamics_mse": round(final_dyn_loss, 6),
        "phase_role_distribution": phase_role_summary,
        "onnx_path": str(onnx_out),
        "onnx_size_bytes": onnx_out.stat().st_size,
        "wm_onnx_path": str(wm_onnx_out),
        "wm_onnx_size_bytes": wm_onnx_out.stat().st_size,
    }
    return policy, metrics


def run_continuous_soak(
    policy: HarappanLogisticsPolicyNet,
    sim_minutes: float = 10.0,
    wall_seconds: float = 0.0,
) -> dict:
    """Verify continuous Jolt bullock-cart hinge constraints + road bounds + crowd clearance over >=10 sim minutes."""
    sim = _rt_core.IvcMohenjoDaroSim(_rt_core.PhysicsRegimeConfig.make_high_fidelity(False))
    sim.reset(2500)
    sim.solar_hour = 6.0
    sim.set_auto_advance_solar(True)

    obs_t = torch.from_numpy(np.asarray(sim.obs_view()))
    carts_t = torch.from_numpy(np.asarray(sim.cart_states_view()))
    wheels_t = torch.from_numpy(np.asarray(sim.wheel_poses_view()))
    citizens_t = torch.from_numpy(np.asarray(sim.citizen_states_view()))

    target_steps = max(1, int(round(sim_minutes * 60.0 * 60.0)))  # 60 Hz -> 36,000 steps for 10 minutes
    t0 = time.perf_counter()
    step_idx = 0
    max_cart_speed = 0.0
    max_axle_drift_m = 0.0
    max_road_lateral_err_m = 0.0
    min_cart_cit_clearance_m = 999.0
    min_citizen_pairwise_m = 999.0
    peak_yielded_carts = 0
    roles_seen: set[int] = set()

    with torch.no_grad():
        while step_idx < target_steps or (time.perf_counter() - t0) < wall_seconds:
            act = policy(obs_t.unsqueeze(0)).squeeze(0).numpy()
            sim.step(act)
            step_idx += 1

            if step_idx % 120 == 0:
                if not sim.all_transforms_finite():
                    raise RuntimeError(f"Non-finite transform detected at step {step_idx}!")
                speeds = torch.sqrt(carts_t[:, 7] ** 2 + carts_t[:, 9] ** 2)
                max_cart_speed = max(max_cart_speed, float(torch.max(speeds).item()))
                max_road_lateral_err_m = max(max_road_lateral_err_m, float(sim.max_road_lateral_error_m()))
                min_cart_cit_clearance_m = min(min_cart_cit_clearance_m, float(sim.min_cart_citizen_clearance_m()))
                peak_yielded_carts = max(peak_yielded_carts, int(sim.yielded_carts_count()))

                # Check Jolt hinge joint integrity: each wheel center remains ~0.76 m from its chassis center!
                for ci in range(NUM_CARTS):
                    c_pos = carts_t[ci, 0:3]
                    for w_off in (0, 1):
                        w_pos = wheels_t[ci * 2 + w_off, 0:3]
                        dist = float(torch.linalg.norm(w_pos - c_pos).item())
                        max_axle_drift_m = max(max_axle_drift_m, abs(dist - 0.764))

                # Check 3D pairwise citizen separation (ensure zero stacking/flickering on ramp or plazas)
                if step_idx >= 240:
                    cit_xyz = citizens_t[:, 0:3]
                    pdist = torch.cdist(cit_xyz, cit_xyz) + torch.eye(NUM_CITIZENS) * 999.0
                    min_citizen_pairwise_m = min(min_citizen_pairwise_m, float(torch.min(pdist).item()))

                for r in torch.unique(citizens_t[:, 5].round().to(torch.int64)).tolist():
                    roles_seen.add(int(r))

    elapsed = time.perf_counter() - t0
    assert sim.all_transforms_finite(), "Final soak state failed finiteness check!"
    assert max_axle_drift_m < 0.25, f"Excessive Jolt wheel hinge drift: {max_axle_drift_m:.4f} m"
    assert max_road_lateral_err_m < 4.55, f"Bullock cart drifted off 9m road corridor: {max_road_lateral_err_m:.3f} m"
    assert min_citizen_pairwise_m >= 0.70, f"Citizens stacked too close (<0.70 m): {min_citizen_pairwise_m:.3f} m"

    return {
        "total_steps": step_idx,
        "simulated_minutes_at_60hz": round(step_idx / 3600.0, 2),
        "wall_elapsed_sec": round(elapsed, 3),
        "steps_per_sec": round(step_idx / max(elapsed, 1e-6), 1),
        "all_transforms_finite": bool(sim.all_transforms_finite()),
        "max_cart_speed_mps": round(max_cart_speed, 3),
        "max_jolt_wheel_hinge_drift_m": round(max_axle_drift_m, 4),
        "max_road_lateral_error_m": round(max_road_lateral_err_m, 3),
        "min_cart_citizen_clearance_m": round(min_cart_cit_clearance_m, 3),
        "min_pairwise_citizen_dist_m": round(min_citizen_pairwise_m, 3),
        "peak_yielded_carts": peak_yielded_carts,
        "citizen_schedule_roles_observed": sorted(roles_seen),
        "final_solar_hour": round(float(sim.solar_hour), 3),
    }


def stream_live_udp_bridge(
    policy: HarappanLogisticsPolicyNet,
    host: str,
    port: int,
    duration_sec: float,
    hz: float = 60.0,
) -> None:
    """Stream live Jolt carts, rotating wheels, zebus & 220 citizens over UDP StateBridge into Studio."""
    sim = _rt_core.IvcMohenjoDaroSim(_rt_core.PhysicsRegimeConfig.make_high_fidelity(False))
    sim.reset(2500)
    obs_t = torch.from_numpy(np.asarray(sim.obs_view()))
    carts_np = np.asarray(sim.cart_states_view())
    wheels_np = np.asarray(sim.wheel_poses_view())
    zebus_np = np.asarray(sim.zebu_poses_view())
    citizens_np = np.asarray(sim.citizen_states_view())

    dt_wall = 1.0 / max(1.0, hz)
    t_end = time.perf_counter() + duration_sec
    packets = 0

    with StateBridgeClient(host=host, port=port, source_name="IVC_PyTorch_WorldModel") as bridge, torch.no_grad():
        while time.perf_counter() < t_end:
            t_frame = time.perf_counter()
            act = policy(obs_t.unsqueeze(0)).squeeze(0).numpy()
            sim.step(act)

            prims: dict[str, PrimState] = {}
            for i in range(NUM_CARTS):
                c = carts_np[i]
                prims[f"/World/DynamicAgents/Cart_{i:02d}"] = PrimState(pos=c[0:3], quat=c[3:7])
                z = zebus_np[i]
                prims[f"/World/DynamicAgents/Zebu_{i:02d}"] = PrimState(pos=z[0:3], quat=z[3:7])
            for i in range(NUM_WHEELS):
                w = wheels_np[i]
                prims[f"/World/DynamicAgents/Wheel_{i:02d}"] = PrimState(pos=w[0:3], quat=w[3:7])
            for i in range(NUM_CITIZENS):
                p = citizens_np[i]
                hy = (float(p[3]) + math.pi) * 0.5
                prims[f"/World/DynamicAgents/Citizen_{i:03d}"] = PrimState(
                    pos=p[0:3],
                    quat=(0.0, math.sin(hy), 0.0, math.cos(hy)),
                )

            bridge.send_frame(int(sim.step_count()), float(sim.step_count()) / 60.0, prims)
            packets += 1
            rem = dt_wall - (time.perf_counter() - t_frame)
            if rem > 0.0:
                time.sleep(rem)

    print(f"Streamed {packets} UDP StateBridge frames to {host}:{port}.")


def main() -> None:
    parser = argparse.ArgumentParser(description="Mohenjo-daro nanobind PyTorch Logistics Policy & World Model")
    parser.add_argument(
        "--onnx-out",
        type=Path,
        default=ROOT / "assets" / "ivc" / "models" / "ivc_logistics_policy.onnx",
    )
    parser.add_argument(
        "--wm-onnx-out",
        type=Path,
        default=ROOT / "assets" / "ivc" / "models" / "ivc_crowd_dynamics_wm.onnx",
    )
    parser.add_argument(
        "--ckpt-out",
        type=Path,
        default=ROOT / "assets" / "ivc" / "models" / "ivc_world_model.pt",
    )
    parser.add_argument("--report-out", type=Path, default=ROOT / "build" / "gate4_policy_soak_report.json")
    parser.add_argument("--epochs", type=int, default=55)
    parser.add_argument("--soak-sim-minutes", type=float, default=10.0)
    parser.add_argument("--wall-soak-seconds", type=float, default=0.0)
    parser.add_argument("--stream-udp", action="store_true")
    parser.add_argument("--bridge-host", type=str, default="127.0.0.1")
    parser.add_argument("--bridge-port", type=int, default=5555)
    parser.add_argument("--stream-seconds", type=float, default=30.0)
    args = parser.parse_args()

    policy, train_metrics = train_and_export_policy(
        args.onnx_out,
        args.wm_onnx_out,
        args.ckpt_out,
        epochs=args.epochs,
    )
    soak_metrics = run_continuous_soak(
        policy,
        sim_minutes=args.soak_sim_minutes,
        wall_seconds=args.wall_soak_seconds,
    )

    report = {
        "project": "Indus Valley Civilization (Mature Harappan c. 2500 BCE) Simulation v1.0",
        "training": train_metrics,
        "soak_verification": soak_metrics,
    }
    args.report_out.parent.mkdir(parents=True, exist_ok=True)
    args.report_out.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))

    if args.stream_udp:
        stream_live_udp_bridge(
            policy,
            host=args.bridge_host,
            port=args.bridge_port,
            duration_sec=args.stream_seconds,
        )


if __name__ == "__main__":
    main()
