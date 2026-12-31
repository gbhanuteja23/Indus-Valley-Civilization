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
        return self.net(state) * 0.65


class HarappanCrowdDynamicsModel(nn.Module):
    """One-step residual world model predicting next 130-D urban logistics & crowd-density observation."""

    def __init__(self, obs_dim: int = OBS_DIM, act_dim: int = ACT_DIM, hidden: int = 192) -> None:
        super().__init__()
        self.backbone = nn.Sequential(
            nn.Linear(obs_dim + act_dim, hidden),
            nn.SiLU(),
            nn.LayerNorm(hidden),
            nn.Linear(hidden, hidden),
            nn.SiLU(),
            nn.Linear(hidden, obs_dim),
        )

    def forward(self, state: torch.Tensor, action: torch.Tensor) -> torch.Tensor:
        return state + self.backbone(torch.cat([state, action], dim=-1))


def compute_crowd_aware_target_actions(
    street_nodes_t: torch.Tensor,
    cart_states_t: torch.Tensor,
    citizen_states_t: torch.Tensor,
    solar_hour: float,
) -> torch.Tensor:
    """Compute teacher cart throttle/steer refinements from zero-copy street-node & citizen tensors.

    - Modulates bullock-cart speed down smoothly when approaching dense citizen crossings at public wells,
      Central Avenue crossroads markets, or the Citadel ceremonial ramp foot.
    - Applies gentle lateral right-hand passing bias when citizens or opposing carts occupy the forward corridor.
    - Accelerates smoothly on clear 9.0 m N-S avenue stretches during morning & midday grain/pottery haul hours.
    """
    actions = torch.zeros((NUM_CARTS, 2), dtype=torch.float32)
    cart_pos_xz = cart_states_t[:, [0, 2]]  # (14, 2)
    q = cart_states_t[:, 3:7]               # visual quat (qx, qy, qz, qw); travel forward is -Z of visual!

    # Travel forward vector in world XZ from visual quaternion (-Z rotated by q)
    qx, qy, qz, qw = q[:, 0], q[:, 1], q[:, 2], q[:, 3]
    fwd_x = -2.0 * (qx * qz + qw * qy)
    fwd_z = -(1.0 - 2.0 * (qx * qx + qy * qy))
    fwd_norm = torch.clamp(torch.sqrt(fwd_x * fwd_x + fwd_z * fwd_z), min=1e-4)
    fwd_x = fwd_x / fwd_norm
    fwd_z = fwd_z / fwd_norm
    right_x = -fwd_z
    right_z = fwd_x

    cit_xz = citizen_states_t[:, [0, 2]]  # (220, 2)
    is_active_trade = 1.0 if (6.0 <= solar_hour <= 17.5) else 0.35

    for ci in range(NUM_CARTS):
        rel = cit_xz - cart_pos_xz[ci].unsqueeze(0)  # (220, 2)
        dist = torch.sqrt(torch.sum(rel * rel, dim=-1) + 1e-6)
        ahead = rel[:, 0] * fwd_x[ci] + rel[:, 1] * fwd_z[ci]
        lat = rel[:, 0] * right_x[ci] + rel[:, 1] * right_z[ci]

        in_corridor = (ahead > 0.5) & (ahead < 11.0) & (torch.abs(lat) < 3.4)
        if torch.any(in_corridor):
            min_ahead = float(torch.min(dist[in_corridor]).item())
            mean_lat = float(torch.mean(lat[in_corridor]).item())
            # Smooth slowdown proportional to forward crowd proximity
            thr = max(-0.85, min(0.35, (min_ahead - 6.5) / 4.5))
            # Steer gently away from the denser side of pedestrian flow within the 9m street
            steer = -0.45 if mean_lat >= 0.0 else +0.45
        else:
            # Clear 9.0m avenue corridor: boost logistics haul cruise slightly during active hours
            node_rel = street_nodes_t[:, :2] - cart_pos_xz[ci].unsqueeze(0)
            nearest_idx = int(torch.argmin(torch.sum(node_rel * node_rel, dim=-1)).item())
            local_crowd = float(street_nodes_t[nearest_idx, 2].item())
            thr = (0.45 if local_crowd < 2.2 else -0.15) * is_active_trade
            steer = 0.0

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
    ckpt_out: Path,
    epochs: int = 45,
    steps_per_phase: int = 700,
) -> tuple[HarappanLogisticsPolicyNet, dict]:
    """Collect Dawn/Midday/Dusk zero-copy rollouts, train PyTorch policy & world model, and export ONNX."""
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

    # Sample across the 3 canonical Harappan solar phases: Dawn (06:30), Midday (12:30), Dusk (17:45)
    schedule_phases = [
        ("dawn_wells_great_bath", 6.50, 2501),
        ("midday_avenue_trade_granary", 12.50, 2502),
        ("dusk_courtyard_return", 17.75, 2503),
    ]
    phase_role_summary: dict[str, dict[str, int]] = {}

    for phase_name, start_hour, seed in schedule_phases:
        sim.reset(seed)
        sim.solar_hour = start_hour
        sim.set_auto_advance_solar(True)

        for _ in range(steps_per_phase):
            s_cur = obs_t.clone()
            act_target = compute_crowd_aware_target_actions(nodes_t, carts_t, citizens_t, sim.solar_hour)
            sim.step(act_target.numpy())
            s_nxt = obs_t.clone()

            states_buf.append(s_cur)
            actions_buf.append(act_target)
            next_states_buf.append(s_nxt)

        roles = citizens_t[:, 5].round().to(torch.int64)
        phase_role_summary[phase_name] = {
            "dawn_wells_bath": int((roles == 0).sum().item()),
            "midday_trade": int((roles == 1).sum().item()),
            "dusk_home": int((roles == 2).sum().item()),
        }

    S = torch.stack(states_buf, dim=0)
    A = torch.stack(actions_buf, dim=0)
    S_next = torch.stack(next_states_buf, dim=0)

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
            sb, ab, snb = S[idx], A[idx], S_next[idx]

            pred_a = policy(sb)
            pred_sn = dynamics(sb, ab)

            loss_pol = torch.mean((pred_a - ab) ** 2)
            loss_dyn = torch.mean((pred_sn - snb) ** 2)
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

    metrics = {
        "zero_copy_tensor_shapes": {k: list(v) for k, v in shapes.items()},
        "dataset_transitions": int(n_samples),
        "policy_mse": round(final_pol_loss, 6),
        "dynamics_mse": round(final_dyn_loss, 6),
        "phase_role_distribution": phase_role_summary,
        "onnx_path": str(onnx_out),
        "onnx_size_bytes": onnx_out.stat().st_size,
    }
    return policy, metrics


def run_continuous_soak(
    policy: HarappanLogisticsPolicyNet,
    sim_minutes: float = 10.0,
    wall_seconds: float = 0.0,
) -> dict:
    """Verify continuous Jolt bullock-cart hinge constraints + PyTorch policy stability over >=10 sim minutes."""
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
    roles_seen: set[int] = set()

    with torch.no_grad():
        while step_idx < target_steps or (time.perf_counter() - t0) < wall_seconds:
            act = policy(obs_t.unsqueeze(0)).squeeze(0).numpy()
            sim.step(act)
            step_idx += 1

            if step_idx % 300 == 0:
                if not sim.all_transforms_finite():
                    raise RuntimeError(f"Non-finite transform detected at step {step_idx}!")
                speeds = torch.sqrt(carts_t[:, 7] ** 2 + carts_t[:, 9] ** 2)
                max_cart_speed = max(max_cart_speed, float(torch.max(speeds).item()))

                # Check Jolt hinge joint integrity: each wheel center remains ~0.76 m from its chassis center!
                for ci in range(NUM_CARTS):
                    c_pos = carts_t[ci, 0:3]
                    for w_off in (0, 1):
                        w_pos = wheels_t[ci * 2 + w_off, 0:3]
                        dist = float(torch.linalg.norm(w_pos - c_pos).item())
                        max_axle_drift_m = max(max_axle_drift_m, abs(dist - 0.764))
                for r in torch.unique(citizens_t[:, 5].round().to(torch.int64)).tolist():
                    roles_seen.add(int(r))

    elapsed = time.perf_counter() - t0
    assert sim.all_transforms_finite(), "Final soak state failed finiteness check!"
    assert max_axle_drift_m < 0.25, f"Excessive Jolt wheel hinge drift: {max_axle_drift_m:.4f} m"

    return {
        "total_steps": step_idx,
        "simulated_minutes_at_60hz": round(step_idx / 3600.0, 2),
        "wall_elapsed_sec": round(elapsed, 3),
        "steps_per_sec": round(step_idx / max(elapsed, 1e-6), 1),
        "all_transforms_finite": bool(sim.all_transforms_finite()),
        "max_cart_speed_mps": round(max_cart_speed, 3),
        "max_jolt_wheel_hinge_drift_m": round(max_axle_drift_m, 4),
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
        "--ckpt-out",
        type=Path,
        default=ROOT / "assets" / "ivc" / "models" / "ivc_world_model.pt",
    )
    parser.add_argument("--report-out", type=Path, default=ROOT / "build" / "gate4_policy_soak_report.json")
    parser.add_argument("--epochs", type=int, default=45)
    parser.add_argument("--soak-sim-minutes", type=float, default=10.0)
    parser.add_argument("--wall-soak-seconds", type=float, default=0.0)
    parser.add_argument("--stream-udp", action="store_true")
    parser.add_argument("--bridge-host", type=str, default="127.0.0.1")
    parser.add_argument("--bridge-port", type=int, default=5555)
    parser.add_argument("--stream-seconds", type=float, default=30.0)
    args = parser.parse_args()

    policy, train_metrics = train_and_export_policy(args.onnx_out, args.ckpt_out, epochs=args.epochs)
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
