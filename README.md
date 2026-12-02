<p align="center">
	<img width="400" height="400" src=".github/logo.png">
</p>

What is ReHitman?
-----------------

ReHitman is a project dedicated to reverse-engineering Hitman: Blood Money.

Project Goals:
 * Standalone Executable: Fully reverse-engineer the original binary to create a completely independent, buildable source base.
 * Game Scripts: Decompile and reverse-engineer all in-game scripts to regain their complete original source code.

Game Build Information.
------------------------

This project is built for the last build of Hitman Blood Money that IO Interactive released.

Executable String:

	blood-build3-20060616-26123

Install
-------

 1. Download the latest release
 2. Unpack `NVCPL.dll` & `ReHitman.dll` into the game folder
 3. Launch HitmanBloodMoney.exe

Current Project Goals
---------------------

 * [ ] Glacier 1 Engine
  * [x] ZSTL (`zstdlib`)
  * [x] Input system
  * [x] Animation system
    * [x] IK animation
    * [x] Weighted animation
    * [x] `.anm` file format
  * [ ] Audio subsystem - Work, pretty stable
    * [x] DirectSound branch
    * [ ] OpenAL branch
    * [ ] DieselPower branch (unmaintained by IOI)
    * [x] AudioGraph
    * [x] Synth engine
  * [x] Filesystem - Work, stable
    * [x] Generic FS
    * [x] ZIP FS
  * [x] Action system - Work, stable
    * [x] Bindings (dynamic, static)
    * [x] Parsers
  * [x] Platform system (`ZSysInterface`) - Work, stable
  * [x] EventBase - Work, stable
    * [x] Event base core
    * [x] Script event base
  * [x] Geom system - Work, stable
    * [x] Base geom
    * [x] Geom extends
  * [x] COM system - Work, stable
  * [x] UI - Work, stable
    * [x] Legacy UI system
    * [x] XML UI system
  * [x] Physics
    * [x] Fysix engine
    * [x] Rigid bodies
    * [x] Cloth simulation
    * [x] `CRigidBody` event base
  * [x] Pathfinder4
  * [x] ScriptEngine
    * [x] Script engine core & `ZEventBase` integration
    * [x] Save&Load
  * [x] RTP (runtime properties) - Work, stable
  * [x] Serialization layer - Work, stable
  * [ ] Network - skipped
    * [ ] Base
    * [ ] Quazal
  * [x] Material system - `BS_Runtime` - Work, stable
  * [ ] Render
    * [x] Camera system - Work, stable
    * [x] Frontend - Work, stable
    * [x] Backend (some fields not renamed) - Work, stable
    * [x] Objects & Instances - Work, stable
    * [x] Materials - Work, stable
      * [x] Material binders
      * [x] Render state
    * [x] Render context - Work, stable
    * [x] View system - Work, stable
    * [x] Draw system - Work, stable
      * [x] Base interface
      * [x] Base impl
      * [x] D3D9
    * [x] Entries - Work, stable
    * [x] Debug menus -  - Work, stable
  * [ ] Hitman: Blood Money
    * [ ] Gameplay
    * [x] Actors
    * [ ] Player
    * [x] Movement
    * [ ] LevelControls
    * [ ] Script bindings
    * [ ] Per level specific things
  * [ ] Toolset - TBD
  * [ ] Game scripts (see ReHitman/ScriptCS for details)
    * [ ] Hideout - Work in progress
    * [ ] M00
    * [ ] M01
    * [ ] M02
    * [ ] M03
    * [ ] M04
    * [ ] M05
    * [ ] M06
    * [ ] M07 (abandoned, but exists, need re'this)
    * [ ] M08
    * [ ] M09
    * [ ] M10
    * [ ] M11
    * [ ] M12

Credits
------

 * [DronCode](https://github.com/DronCode)
 * [crabovwik](https://github.com/crabovwik)
 * [Daniel Hunter](https://github.com/HHCHunter)
 * [Notexe](https://github.com/Notexe)
 * [RealMiamo](https://github.com/RealMiamo)
 * [Pavledev](https://github.com/pavledev)

Contact Information.
---------------

The team can be contacted in the Project's issue tracker or via Discord (any questions, ideas, etc).

<a href="https://discord.gg/V5grGRw">
	<img src="https://img.shields.io/badge/discord-join-7289DA.svg?logo=discord&longCache=true&style=flat" />
</a>
