# Voltage V3 on the current Rocket League build

This checkout preserves the original Voltage.sln and F9 menu. The
offline-compat branch builds its original components against the locally
generated SDK for Rocket League 261031.63733.533021.

## Build

Run .\build-voltage.ps1 from this folder. It uses Visual Studio 2022 Build
Tools, the sibling VoltageV3-dependencies vcpkg checkout and the SDK files
under RLSDK. Dependencies and the SDK input can be set with -Dependencies
and -Sdk. The DLL is x64/Release/Voltage.dll.

## Run

Open Rocket League in an offline, no-EAC session and reach the main menu
before loading Voltage.dll. Press F9 to open Voltage. Startup and hook
messages are written to Voltage/Logs under the game's working directory.

This branch initializes the original components locally. It requires the
supported game executable and valid SDK globals. The removed ProcessInternal
probe, legacy F8 debug paint action and inventory sync reset are unavailable.

## Verified on this machine

Release x64 linked successfully. In an offline no-EAC Rocket League session,
the original F9 menu opened, the Items and Titles tabs rendered, and both
export buttons produced parseable UTF-8 JSON (9,500 item records and 1,551
title records). This run used the title screen. Inventory writes and the
remaining legacy features still need verification from the main menu.

## Bulk spawning and title workshop

Spawn All, Spawn All (Painted), and Spawn All Titles run in batches of up to
250 with a short pause between batches. Progress and cancellation are shown in
the Items and Titles tabs. Painted spawning follows Voltage's existing
paintable-item flag and paint ID list; individual product/color availability
has not been verified.

The Titles tab includes a local workshop with a preview, color and glow
controls, rainbow mode, and named presets. Presets are stored in
`Voltage/title-presets.json` under the game's working directory. Apply /
refresh enables the custom title and requests a banner refresh.

The generated SDK is checked in for the game version above. The build script
still needs the external vcpkg dependencies; see its parameters. The source
uses Windows and DirectX APIs and is not a native Linux build.
