-- The built-in preset generator (checklist 1.10 / 1.15): writes the Element menu catalogue as Formalize
-- projects (.fpf). Run by the Designer:  "Formalize Designer.exe" --make-presets <Elements folder>
-- Everything is built the way a user builds it in the Designer:
--   - one shape per Component; a closed path is a Region (filled), an open path a Stroke;
--   - a bar is an Action Component: its Region plus the two ends of its Pathing line (START = 0 %,
--     END = 100 %, both on the outline). The Designer makes the line itself (MakeBarPath) when the
--     file is written, so it is exactly what the Pathing tool would make;
--   - texts, portraits, elite icons, maps, action bars, auras and custom code are Components with a role;
--   - parametric shapes carry shape.kind (and shape.points / shape.inner / shape.radius), and their
--     outline comes from the Designer's own shape maker (make_shape), so the Shape menu and the
--     sliders rebuild exactly the same outline.
-- A file holding a Widget (or a Window) adds a new one; a file holding bare Components adds them to the
-- selected Widget. Digits and a space at the start of a folder or file name only set the menu order.
-- Host functions: emit(path, json) hands one Element over; make_shape(kind, l, t, r, b, params) returns
-- the Designer's outline ({x, y, inx, iny, outx, outy, type} per point, handles as offsets).
-- Every piece is a file of its own in presets\; piece "<name>" runs it. They run in this order (a later one may
-- use, or put right, what an earlier one made). Helpers are globals, so every piece sees them.

piece "Base/Maths"
piece "Base/Colours"
piece "Base/Shapes"
piece "Base/Components"
piece "Base/Transforms"
piece "Base/UnitTexts"
piece "Styles/Looks"
piece "Styles/Particles"
piece "Styles/OwnShapes"
piece "Frames/Shared"
piece "Frames/SmallFrame"
piece "Frames/Vesper"
piece "Frames/Bastion"
piece "Frames/Rift"
piece "Frames/Regal"
piece "Frames/Thin"
piece "Frames/Finish"
piece "Styles/Style"
piece "Frames/Setup"
piece "Frames/Ubar"
piece "Frames/Pic"
piece "Frames/RankIcon"
piece "Frames/OrbitRun"
piece "Frames/Plume"
piece "Frames/Halo"
piece "Frames/SlantedPanel"
piece "Frames/Para"
piece "Frames/Stepped"
piece "Frames/HeadTexts"
piece "Frames/Facet"
piece "Frames/StraightSlant"
piece "Frames/Crest"
piece "Frames/Slant"
piece "Frames/Crescent"
piece "Frames/Frame"
piece "Frames/Raid"
piece "Widgets/Bars"
piece "Widgets/Setup"
piece "Widgets/ActionbarLayer"
piece "Widgets/WithCollapse"
piece "Widgets/Ab"
piece "Widgets/SmallAb"
piece "Widgets/MicroMenu"
piece "Widgets/BagBar"
piece "Widgets/SettingsButton"
piece "Widgets/Minimap"
piece "Widgets/Chat"
piece "Widgets/QuestTracker"
piece "Widgets/AuraBars"
piece "Widgets/AuraIcons"
piece "Widgets/Meter"
piece "Widgets/Threat"
piece "Widgets/ThreatGauge"
piece "Widgets/CastBar"
piece "Widgets/RepBar"
piece "Widgets/Clock"
piece "Widgets/CustomElement"
piece "Windows/Setup"
piece "Windows/Part"
piece "Windows/Chrome"
piece "Windows/WorldMap"
piece "Base/Project"
piece "Elements/Bars"
piece "Elements/Texts"
piece "Elements/Icons"
piece "Elements/Widgets"
piece "Elements/Windows"
piece "Elements/Shapes"
piece "Elements/Custom"
piece "VFX/FireAndHeat"
piece "VFX/ColdAndStorm"
piece "VFX/Magic"
piece "VFX/Light"
piece "VFX/Warnings"
piece "VFX/Style"
piece "VFX/GoingOn"
piece "Elements/Menu"
piece "Elements/Update1"
piece "Windows/Ctl"
piece "Windows/OnPage"
piece "Windows/Opts"
piece "Windows/StyleKit"
piece "Windows/SettingsWindow"
piece "Windows/BagWindow"
piece "Windows/BigFrame"
piece "Windows/NameSetting"
piece "Elements/Families"
piece "UIs/List"
piece "UIs/NewWidgets"
piece "UIs/Places"
piece "UIs/Parents"
piece "UIs/Write"
piece "Catalogues/Sources"
piece "Catalogues/SettingKeys"
piece "Catalogues/Types"
piece "Catalogues/Write"

catalogue()
families()
update1()
complete_uis()
catalogues()
print(("preset_gen: %d elements made"):format(count))

