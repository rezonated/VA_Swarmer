# VA_Swarmer

A co-op top-down musou game for 1 to 4 players in Unreal Engine 5.9, with up to 5,500 enemies in the arena at once. One Windows player hosts a listen server, and the others join from Windows or from Chrome (a Wasm build on WebGPU).

## The problem

A musou game puts a few heroes against a crowd of weak enemies, called fodder here. The crowd has to be large, and every hit has to feel immediate. In this game up to four players share the crowd, and any of them may play in a browser.

Multiplayer adds three requirements:

* Every player sees the same crowd.
* The server decides every hit, so a client cannot claim kills it did not make.
* The attacker sees hit feedback in the frame of the hit, without waiting for a round trip to the server.

## Approach

### Fodder as Mass entities on the host

The host simulates fodder as Mass entities. A fodder is a few plain fragments stored in contiguous chunks, and processors update many fodder per call, most of them on worker threads. No fodder has an actor, a tick function or a movement component. Clients keep a mirror of the fodder they receive.

* [`UVA_SwarmHordeSubsystem`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Public/VA_SwarmHordeSubsystem.h): the horde of one world. The simulation on the host, the client mirror, the rewind history, the hit target provider and the render feed.
* [`UVA_SwarmFodderTrait`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Public/VA_SwarmFodderTrait.h): the fragments a fodder gets on the host and on clients.
* [`FVA_SwarmMoveFragment`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Public/VA_SwarmHordeTypes.h), `FVA_SwarmBrainFragment`, `FVA_SwarmHealthFragment`: position and velocity, the state machine, and health.
* [`UVA_SwarmBrainProcessor`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Processors/VA_SwarmBrainProcessor.h): the fodder state machine, and the range and arc check at the hit moment of a fodder attack.

### Steering: flow field, spatial grid and ring slots

One flow field toward the players serves every fodder, so no fodder searches for its own path. A worker thread solves the field again when the goals change. Near a player, a fodder takes a slot on the rings around that player, and only a fodder holding an attack token may attack. A player faces a few attackers at a time while the rest wait on the outer rings. A spatial grid, rebuilt each frame with a counting sort, finds the neighbors each fodder keeps its distance from. It does not allocate once its arrays reach the horde cap.

* [`UVA_FlowFieldSubsystem`](Plugins/VA_FlowField/Source/VA_FlowField/Public/VA_FlowFieldSubsystem.h) and [`FVA_FlowFieldGrid`](Plugins/VA_FlowField/Source/VA_FlowField/Public/VA_FlowFieldGrid.h): the arena grid and the flow field.
* [`UVA_SwarmSteeringProcessor`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Processors/VA_SwarmSteeringProcessor.h): follows the flow field or seeks the ring slot, and keeps apart from grid neighbors. Runs in parallel over chunks.
* [`FVA_SwarmSpatialGrid`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/VA_SwarmSpatialGrid.h) and [`UVA_SwarmGridProcessor`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Processors/VA_SwarmGridProcessor.h): the neighbor grid.
* [`FVA_SwarmRings`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/VA_SwarmRings.h): ring slots and attack tokens.

### Replication: Iris with packed fodder in blocks of 63

The host sends fodder to each client through Iris.

* A fodder update is its packed network ID and 55 bits: positions in 2 cm steps from the arena center (16 bits each, and no height, because the arena is flat), a yaw byte, the state, a health byte and the move clip.
* Fodder go in blocks of 63, one carrier actor per block. Iris gives a fast array 63 change bits. It sends an update bigger than one packet as a huge object and waits for its ack before the next send, so the next update is huge again. A block of 63 keeps each update within a packet.
* The game's own replication processor finds each client's adds and changes on worker threads. The engine's `UMassReplicationProcessor`, which it replaces, sorted every entity handle for each client in turn on the game thread.
* Fodder within 15 m of a player update at 20 Hz, within 30 m at 5 Hz, and farther ones at 2 Hz.
* Delta compression sends positions and yaw as differences from the last state the client acknowledged, in 6 or 9 bits for a small move.
* `net.Iris.ReplicationWriterMaxAllowedPacketsIfNotHugeObject=16` in `Config/DefaultEngine.ini` lets Iris write 16 packets a frame to a connection. At the default of 3, a 60 FPS host sends 3,000 near fodder about 7 updates a second.
* Clients draw near fodder 50 ms behind their newest sample and extrapolate far ones.

Classes:

* [`FVA_SwarmReplicatedAgent`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Replication/VA_SwarmReplicatedAgent.h) and [`FVA_SwarmReplicatedAgentNetSerializer`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Replication/VA_SwarmReplicatedAgentNetSerializer.cpp): the payload and its Iris serializer.
* [`AVA_SwarmBlockCarrier`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Replication/VA_SwarmReplicatedAgent.h): one block of one client's fodder.
* [`AVA_SwarmClientBubbleInfo`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Replication/VA_SwarmReplicatedAgent.h): one per player. Spawns that client's carriers and sends its death records.
* [`UVA_SwarmReplicationProcessor`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Replication/VA_SwarmReplicationProcessor.h): writes the fodder into each client's blocks, in place of the engine processor.
* [`UVA_SwarmClientSmoothingProcessor`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Processors/VA_SwarmClientSmoothingProcessor.h): the client smoothing.

### Fodder drawing: Niagara with vertex animation textures

The host and the clients draw every fodder with one GPU Niagara emitter of mesh particles. The mesh has 2,000 triangles, and 8 animation clips are baked into vertex animation textures, so no fodder has a skeletal mesh or an animation blueprint. Each frame the horde writes the position, yaw, clip and clip start time of every drawn fodder into flat arrays, and particle i reads entry i. Fodder cast no shadows. `NS_Fodder` draws a soft dark disc under each one. In the browser, players and elites get the same disc in place of a cast shadow.

* [`UVA_SwarmRenderFeedProcessor`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Processors/VA_SwarmRenderFeedProcessor.h): fills the arrays and hands them to the Niagara component.
* [`FVA_SwarmCorpses`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/VA_SwarmCorpses.h): client bodies of dead fodder, shown as soon as the death record arrives.
* [`VA_SwarmBlobShadow`](Plugins/VA_SwarmGame/Source/VA_SwarmGame/Private/VA_SwarmBlobShadow.h): the disc under players and elites when shadows are off.
* Content: `Content/Swarm/FX/NS_Fodder`, `Content/Swarm/Characters/Fodder/SM_Fodder` and `M_FodderVAT`.

### Damage: GAS with one ability system component for the horde

The Gameplay Ability System applies all damage and heals, to players, elites and fodder alike. Fodder health lives in a Mass fragment, and one actor holds a single ability system component for the whole horde. A combo hit on a fodder applies its effect to that actor with the fodder's network ID in the hit result, and fodder attacks on players come from it.

* [`AVA_SwarmHordeProxy`](Plugins/VA_SwarmGame/Source/VA_SwarmGame/Public/GAS/VA_SwarmHordeProxy.h): the horde's ability system component.
* [`UVA_SwarmHordeSet`](Plugins/VA_SwarmGame/Source/VA_SwarmGame/Public/GAS/VA_SwarmAttributeSets.h) and `UVA_SwarmHealthSet`: the attribute sets of the horde and of players and elites.
* [`UVA_SwarmDamageHandler`](Plugins/VA_SwarmGame/Source/VA_SwarmGame/Public/GAS/VA_SwarmDamageHandler.h): fodder damage through the horde, kill credit, kill heals, and damage numbers sent once per frame.
* [`UVA_SwarmEffect_Damage`](Plugins/VA_SwarmGame/Source/VA_SwarmGame/Public/GAS/VA_SwarmEffects.h) and the other effects in the same file.

### Hits: combos, sword sweeps and server rewind

Combos and sword sweeps come from the `VA_CombatPlugins` submodule. `UVA_ComboComponent` runs the combo montages, and `UVA_TracerComponent` sweeps the sword during their trace windows. The horde answers the sweeps as an `IVA_TraceTargetProvider`. On the host, a remote player's sweep tests fodder and elites at the positions that player saw, read from a history of recent positions. A client tests the positions it drew and plays the hit feedback in the same frame. The host's result decides the damage.

* [`FVA_SwarmTargetProvider`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/VA_SwarmTargetProvider.h): the horde's trace target provider.
* [`FVA_SwarmHistory`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/VA_SwarmHistory.h) and [`UVA_SwarmHistoryProcessor`](Plugins/VA_SwarmHorde/Source/VA_SwarmHorde/Private/Processors/VA_SwarmHistoryProcessor.h): the rewind history, a ring of position snapshots in flat arrays.
* [`AVA_SwarmCharacter`](Plugins/VA_SwarmGame/Source/VA_SwarmGame/Public/VA_SwarmCharacter.h): the player character with the combo and tracer components.
* [`UVA_SwarmHitstopComponent`](Plugins/VA_SwarmGame/Source/VA_SwarmGame/Private/VA_SwarmHitstop.h): attacker hitstop.

### Health bars and damage numbers

VA_SwarmOverhead reads fodder bars from Mass data and draws the bars, their labels and the damage numbers in one raster pass after tonemapping, with one instanced draw for each. Instance data stays in persistent vertex buffers, and each frame copies only the new damage numbers. The shaders compile for ES3_1 and SM5. The game and the overhead plugin share only VA_SwarmCore, so the game builds and runs without the overhead plugin.

* [`UVA_SwarmPresentationSubsystem`](Plugins/VA_SwarmCore/Source/VA_SwarmCore/Public/VA_SwarmPresentationSubsystem.h): the game writes bars and damage numbers here, and the overhead plugin reads them.
* [`UVA_SwarmOverheadSubsystem`](Plugins/VA_SwarmOverhead/Source/VA_SwarmOverhead/Private/VA_SwarmOverheadSubsystem.h): collects each frame's bars and numbers on the game thread.
* [`FVA_OverheadViewExtension`](Plugins/VA_SwarmOverhead/Source/VA_SwarmOverhead/Private/VA_SwarmOverheadViewExtension.h): draws them on the render thread.
* [`UVA_SwarmOverheadGatherProcessor`](Plugins/VA_SwarmOverhead/Source/VA_SwarmOverhead/Private/VA_SwarmOverheadGatherProcessor.h): visits only the fodder whose bar shows.
* [`FVA_SwarmOverheadNumberRing`](Plugins/VA_SwarmOverhead/Source/VA_SwarmOverhead/Private/VA_SwarmOverheadNumberRing.h): the damage number ring.

### One renderer for Windows and the browser

Packaged Windows runs the mobile renderer at ES3_1, the same renderer as the browser, on D3D11. The host draws what a Chrome player sees, with the same shaders and materials, so a rendering cost found on Windows, such as the fodder shadow pass, also shows up in the browser. D3D11 replaced D3D12 because D3D12 had hitches of 170 ms or more about every 24 frames. The `Plugins/ForwardRender` submodule is an editor plugin that adds a mobile forward rendering quality toggle and updates the light vector in editor viewports.

Browser clients load the Wasm package from an HTTPS server and reach the host's UDP port through a WebSocket relay. `ServeWeb.cmd` starts both.

* [`UVA_SwarmGameInstance`](Plugins/VA_SwarmGame/Source/VA_SwarmGame/Public/VA_SwarmGameInstance.h): `-SwarmHost` and `-SwarmJoin=<address>:<port>`, and the failure message the lobby shows.
* [`AVA_SwarmPlayerController`](Plugins/VA_SwarmGame/Source/VA_SwarmGame/Public/VA_SwarmPlayerController.h): input, aim, and the signal a browser client sends when its tab is hidden.

### Plugins

| Plugin | Contents |
|---|---|
| VA_SwarmCore | Types the game and the overhead plugin share, quantization, gameplay tags |
| VA_FlowField | Arena grid and flow field |
| VA_SwarmHorde | Mass fodder: simulation, replication, rewind history, render feed |
| VA_SwarmGame | Game mode, player character, GAS, elites, HUD |
| VA_SwarmOverhead | Health bars and damage numbers |
| VA_SwarmBench | Autopilot, client frame reports, scripted scenes |
| VA_CombatPlugins (submodule) | VA_ComboSequencer combos and VA_Tracer sweeps |
| ForwardRender (submodule) | Mobile forward rendering quality toggle in the editor |

## Results along the way

Today the arena holds 5,500 fodder. At that count the host's frame p95 is 7.72 ms at 3840x2560, a Chrome client's p95 is 8 to 11 ms, and the host sends 377 KB/s to each client. The line for a frame is 16.7 ms (60 FPS). The steps that got here, in order, from packaged builds unless the setup says otherwise:

| Step | Result | Setup |
|---|---|---|
| Starting point, VA_Musou | 1,200 skeletal mesh enemies at 27 FPS | 3840x2560 |
| Niagara against instanced static meshes, both with vertex animation textures | Windows GPU time 3% lower with Niagara at 3,000 fodder and 12% lower at 5,000. Chrome draws 197 frames a second with Niagara against 144 at 3,000 | Shipping at 3840x2560, Wasm Development in Chrome |
| Packed fodder payload | 11.7 to 11.9 bytes per fodder update, against a line of 12 | Listen host and one client |
| Blocks of 63, 16 packets a frame | From about 3 to 11.6 updates a second per fodder, about 430 KB/s | Editor `-game`, 3,000 fodder, 100 ms lag, 1% loss |
| Overhead rewrite against the Mass Overhead plugin | 5,000 bars: CPU 0.29 ms against 2.5 to 2.9 ms, GPU 0.66 ms against 1.55 to 1.58 ms. Lower on every benchmark row | Development editor `-game`, 3840x2560 |
| Host with 3 clients | Frame p95 12.23 ms at 3,000 fodder | Shipping host at 3840x2560, two Windows clients and Chrome |
| Shadows in Chrome | Client p95 28.48 ms with shadows, 9.01 ms without. Turning off only the fodder shadow casters gives 15.05 ms against 26.74 ms | 3,000 fodder |
| Solo stress ramp | Host p95 12.0 ms at 5,500 fodder, 18.1 ms at 6,000. The cap became 5,500 | Shipping, 3840x2560 offscreen |
| D3D12 against D3D11 | Worst frames per 600: 170 to 260 ms on D3D12, 27 to 39 ms on D3D11. Windows runs D3D11 | 3,000 fodder, 3840x2560 offscreen |
| Own replication processor | Host game thread mean from 22.85 ms to 9.17 ms, its replication part from 13.75 ms to 1.18 ms | 3 clients, 5,500 fodder |
| Blob shadows for fodder | Host GPU mean from 10.09 ms to 4.68 ms, frame p95 from 24.39 ms to 7.72 ms. Chrome client p95 10.98 ms | 5,500 fodder, 3840x2560 offscreen |
| Blob shadows for players and elites in the browser | The Chrome client draws 14% more frames (16,654 against 14,512 in 90 s) | 5,500 fodder |
| Delta compression | Host upload to one client from 786 to 810 KB/s down to 377 KB/s at p95, 380 KB/s with 5% packet loss. The budget is 850 KB/s per client | 5,500 fodder, one Chrome client |

A Chrome p95 is the 95th percentile of the frame times in each second, as the client reports them to the host.

## Test PC

All numbers come from one PC, with the host and its clients running on it together.

* CPU: AMD Ryzen 9 5950X, 16 cores, 32 threads
* GPU: NVIDIA GeForce RTX 3070 Ti, driver 32.0.15.9636
* RAM: 128 GB DDR4-3600 (4x32 GB)
* Storage: WD Blue SA510 2 TB, 2x Samsung 990 PRO 2 TB
* Display: BenQ RD280U, 3840x2560 at 60 Hz
* OS: Windows 11 Pro, build 26100
* Upload: 25.5 Mbit/s, measured with four streams

## Requirements

* Unreal Engine 5.9 from the Epic Games Launcher (changelist 60738873). Players must use builds from the same engine build.
* emscripten 6.0.10 for Wasm packaging.

## Clone

```
git clone --recurse-submodules https://github.com/rezonated/VA_Swarmer
```

Two plugins are submodules:

* `Plugins/VA_CombatPlugins` from `rezonated/VA_CombatPlugins`.
* `Plugins/ForwardRender` from `Vaei/ForwardRender`.

## Build and package

Open `VA_Swarmer.uproject` with UE 5.9, or build the editor target `VA_SwarmerEditor`. Package from the repository root:

```
PackageGame.cmd -Platform Win64 -Config Shipping
PackageGame.cmd -Platform Wasm -Config Development
```

Packages go to `Packaged\Windows` and `Packaged\Wasm`. Wasm needs emscripten 6.0.10 in `C:\emsdk-6.0.10` (`-EmsdkRoot` for another folder).

## Host and join

```
RunHost.cmd                          host the arena on UDP port 7777
RunClient.cmd -HostAddress 192.168.1.20
```

Shipping builds ignore a map on the command line, so the host starts with `-SwarmHost` and a client with `-SwarmJoin=<address>:<port>`.

## Browser clients

1. Run `MakeLanCert.cmd` once on the host. It writes `Saved\Certs`. Add `-TrustOnThisPC` to trust the certificate in Chrome on the host itself.
2. On each client machine, import `Saved\Certs\VA_Swarmer_LAN_Root.cer` into "Trusted Root Certification Authorities".
3. Run `ServeWeb.cmd` on the host. It serves `Packaged\Wasm` over HTTPS on port 8443, starts the WebSocket relay on port 8889, and prints the page address.
4. In Chrome open `https://<host address>:8443/index.html?args=<host address>:7777`. The link's address works in Development packages. A Shipping page keeps only a map from the link.

`ServeWeb.cmd -Local` serves over HTTP on 127.0.0.1 for Chrome on the host PC.

## Autoplay

The autopilot plays the local player through injected Enhanced Input actions, the same path a gamepad takes. It walks to seeded waypoints, aims along its path, repeats a combo of three light attacks and a heavy, and dashes every 4 to 6 s except while it stands at a waypoint.

```
RunHost.cmd -SwarmAutopilot=1
RunClient.cmd -HostAddress 192.168.1.20 -SwarmAutopilot=2
```

| Option | Effect |
|---|---|
| `-SwarmAutopilot=<seed>` | Turns the autopilot on. The seed picks the waypoints. `-SwarmAutopilot` alone uses seed 1. |
| `-SwarmAutopilotRadius=<cm>` | Keeps waypoints within this distance of the arena center. Default 3000. |
| `-SwarmAutopilotHold=<s>` | Seconds to stand at each waypoint. Default 0. |
| `VA.Swarm.Autopilot [0\|1]` | Console command. 1 turns the autopilot on, 0 turns it off, and no argument switches it. Needs a build with a console. |

In a Development browser page, add `-SwarmAutopilot=<seed>` to the link's `?args=`.

* [`UVA_SwarmBenchSubsystem`](Plugins/VA_SwarmBench/Source/VA_SwarmBench/Private/VA_SwarmBenchSubsystem.h): reads the options and adds the autopilot to the local player controller.
* [`UVA_SwarmAutopilotComponent`](Plugins/VA_SwarmBench/Source/VA_SwarmBench/Private/VA_SwarmAutopilotComponent.h): the autopilot.