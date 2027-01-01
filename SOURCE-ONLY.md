# Source-only development branch

This branch shares original editable render-profile tools and an optional Camera Lab plugin for code review. It intentionally excludes Unreal template binary assets, generated configuration, the project descriptor, cache files, credentials, and reference images. It is not a standalone playable checkout. The complete local UE 5.9 project remains on the laptop, and its verified Combat template is unchanged. Camera Lab has not compiled or been enabled: UnrealBuildTool requires a supported MSVC/Visual Studio toolchain. Do not claim that the view toggle is playable yet. A supported toolchain build and in-editor combat smoke test are required before activation.

Public asset synchronization is separate: check Git LFS usage/budget and the applicable Unreal Engine asset distribution terms first.
