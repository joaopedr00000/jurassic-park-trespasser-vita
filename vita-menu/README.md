# Vita native menu preview (not the game)

Separate executable for bringing up the native display and controller. Uses the player's own original ms_bkgnd.tga if placed at ux0:data/trespasser-vita/data/menu/ms_bkgnd.tga (also accepts menu/ms_bkgnd.tga). The original art is never bundled. Menu layout and labels are a reconstruction, not the original DDF execution. Without assets a clearly labeled fallback appears. New Game and Load Game report that the engine is not connected; Options displays diagnostics, Credits and Exit work. No gameplay or guest runtime integration.

Build with VitaSDK: cmake -S vita-menu -B build-vita-menu && cmake --build build-vita-menu. The separate CI builds the VPK then launches it in Vita3K and requires a marker written by the app after 120 display vblanks; captures a screenshot if successful. The marker only proves the native loop ran, not visual fidelity or controller behavior. No claim of success until actual logs and screenshot are checked. CI does not include retail game data. The VPK artifact is explicitly named unvalidated even when packaging succeeds.

Original menu art documentation: https://www.trescom.org/articles/trespasser-file-formats/
