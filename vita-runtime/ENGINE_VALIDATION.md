# Native engine acceptance — English 1.0.116

This is the actual lifted game, distinct from the old B2 menu preview (different title ID). No bundled original game assets. Do not label a package playable based on compile or first frame.

- Supply the original English 1.0.116 game files under `ux0:data/trespasser-vita/`, including matching `trespass.exe` (or a matching `guest.img`), the original data hierarchy and required MSVCIRT DLL. The upstream boot verifies the exact executable hash, not just the version string. Use the upstream installation tools for the version layout if necessary.
- The guest image SHA-256 expected by lift116 is `d88bb548d8f7c893de2d5a2ffb69fa513a3d75b7e5c336990b63ec5cad5679ed`. Required MSVCIRT SHA-256: `647f7534aaaedffa93534e4cb9b24bfcf91524828ff0364d88973be58139e255`.
- Native target initially uses original software renderer and SDL3/GXM for final frame presentation; Vulkan disabled, intro videos skipped (no FFmpeg). No claim of 30 FPS or 3D GPU acceleration.
- On Vita3K: install `Trespasser-Engine.vpk` (JPTV00002), start it, capture the real menu, navigate Options / back, Load Game / back, Credits / back and Exit. Verify New Game reaches Beach separately.
- `ux0:data/trespasser-vita/logs/engine-boot.log`: ENGINE_ENTRY proves native main entered; ENGINE_FRAME proves actual guest frame presentation; ORIGINAL_MAIN_MENU identifies the game's real main-menu window via its vtable. The marker alone does not validate visibility or interactivity; verify screenshot and controller. Missing assets are an explicit failure, not a passing menu test.
- No release until the real menu has passed and remaining limitations are documented. A build with no retail data is only a packaging/startup check.
