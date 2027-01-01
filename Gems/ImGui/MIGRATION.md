# Migrating from Dear ImGui 1.82 to 1.93.1

If your project uses the ImGui gem, you can keep linking `Gem::ImGui.imguilib`.
It now forwards to `Gem::ImGui.Headers`, which provides the gem headers and links Dear ImGui.

For new code, please link `Gem::ImGui.Headers` if you use gem headers like `<ImGuiBus.h>`, or `3rdParty::DearImGui` if you only need Dear ImGui. Include `<imgui/imgui.h>` directly wherever you use Dear ImGui types or functions.

When you rebuild against 1.93.1, check for these API changes.

- `ListBox` and `Combo` getters now return the item text directly. Drop the `const char**` output parameter and use `const char* getter(void* data, int index)`. Update any wrappers that pass the getter along, too.
- If you used `ImGui::GetWindowContentRegionWidth()` to fill the space remaining at the cursor, use `ImGui::GetContentRegionAvail().x`.
- Replace `ImGui::GetFont()->FontSize` with `ImGui::GetFontSize()`. The result already includes the current scale.
- Global font scaling moved from `ImGui::GetIO().FontGlobalScale` to `ImGui::GetStyle().FontScaleMain`.
- `ImDrawList::AddRect` swapped the last two arguments. The order is now `rounding, thickness, flags`.
- Call `ImDrawCmd::GetTexID()` instead of reading `ImDrawCmd::TextureId`.

See the [Dear ImGui changelog](https://github.com/ocornut/imgui/blob/v1.93.1/docs/CHANGELOG.txt) for the full list of upstream changes.
