// Property rows (checklist 1.7, 1.8, 1.9, 0.8). Conditions use: level=, role=,
// frame= (frame type), action, support, visual, container, prop:<key>=<value>,
// and "!" in front to negate. "|" separates alternatives inside one condition.
#include "Ui/PropRows.h"
#include "Anim/Trigger.h"
#include "Core/Trace.h"

namespace fz {

const char* VisualRoles() {
    FZ_TRACE();
    return "picture=Picture,text=Text,portrait=Portrait,elite=Elite / rare / boss icon,casticon=Cast icon,"
           "map=Map,minimap=Mini map,actionbar=Action bar row,aura=Buffs / auras row,chat=Chat messages,"
           "chatinput=Chat input line,questlist=Quest list,button=Button,micromenu=Micro menu,bags=Bag buttons (bag bar),"
           "meter=Meter,cooldowns=Cooldowns,bagitems=Bag window: items,bagsearch=Bag window: search box,"
           "bagmoney=Bag window: money,bagcurrency=Bag window: currencies,bagbar=Bag window: bag slots row,"
           "bagtools=Bag window: toolbar area,custom=Custom Element (code),style=Style part,control=Control (works in game),"
           "plugin=Addon plugin part,pvpicon=PvP icon (supplied by Formalize),restedicon=Rested icon (the game's own art),"
           "fps=FPS counter,status=Combat / rested / PvP status,mail=Mail icon,addonbox=Addon box,pethappy=Pet happiness icon,"
           "ammo=Ammo count,leaveflight=Leave flight / vehicle button,threatmeter=Threat meter,floattext=Floating combat text,"
           "nameplate=Name plate,procoverlay=Proc overlay,combopips=Combo point pips,totems=Totem bar,durability=Durability bars,"
           "bagspace=Bag space,gold=Gold and currency tracker,reptracker=Reputation tracker,xphour=XP per hour,"
           "raidcd=Raid cooldown tracker,dr=Diminishing returns tracker,raidtools=Ready check and raid markers,"
           "mounts=Mount and toy buttons,hearth=Hearthstone button,lockouts=Lockout list,notes=Notes";
}

const char* ActionRoles() {
    FZ_TRACE();
    return "bar=Bar,template=Template bar (cloned per row),timer=Timer bar,swing=Swing timer bar,profbar=Profession skill bar";
}

const std::vector<PropRow>& PropertyRows() {
    FZ_TRACE();
    static const std::vector<PropRow> rows = {
        // ------------------------------------------------------------ every level
        { RowKind::Heading, "", L"Item", "", "", L"" },
        { RowKind::Text, "@name", L"Name", "", "", L"Names are unique within what holds them." },
        { RowKind::Check, "@visible", L"Shown", "", "", L"Hidden items are not drawn and not exported as shown." },
        { RowKind::Number, "@stack", L"Stack level", "0;1000000000;1;0;", "", L"0 is the bottom; higher is drawn on top. Same level: the last used is on top." },
        { RowKind::Heading, "", L"Transform", "", "level=ui|level=window|level=widget|level=component|support", L"" },
        { RowKind::Channel, "x", L"Position X", "-20000;20000;1;0;px", "level=ui|level=window|level=widget|level=component|support;hasshape", L"The left edge, from the left of the screen." },
        { RowKind::Channel, "y", L"Position Y", "-20000;20000;1;0;px", "level=ui|level=window|level=widget|level=component|support;hasshape", L"The top edge, from the top of the screen." },
        { RowKind::Channel, "w", L"Width", "1;20000;1;0;px", "level=ui|level=window|level=widget|level=component|support;hasshape", L"" },
        { RowKind::Channel, "h", L"Height", "1;20000;1;0;px", "level=ui|level=window|level=widget|level=component|support;hasshape", L"" },
        { RowKind::Channel, "scale", L"Scale", "0;10000;1;100;%", "level=ui|level=window|level=widget|level=component|support;hasshape", L"About the anchor." },
        { RowKind::Channel, "rotation", L"Rotation", "-36000;36000;1;0;\u00B0", "level=ui|level=window|level=widget|level=component|support;hasshape", L"About the anchor; clockwise." },
        { RowKind::Channel, "opacity", L"Opacity", "0;100;1;100;%", "!level=effect", L"Multiplied down the whole chain." },
        { RowKind::Channel, "anchorx", L"Anchor X", "0;100;1;50;%", "level=ui|level=window|level=widget|level=component|support;hasshape", L"What it scales and turns about: 0 is its left edge, 100 its right." },
        { RowKind::Channel, "anchory", L"Anchor Y", "0;100;1;50;%", "level=ui|level=window|level=widget|level=component|support;hasshape", L"What it scales and turns about: 0 is its top edge, 100 its bottom." },
        { RowKind::Special, "@points", L"Selected point", "points", "level=component;hasshape", L"" },
        { RowKind::Check, "opacity.break", L"Limit Break", "", "level=component;prop:parentOpacityBelow100=1", L"Ignores the opacity of what holds this Component." },

        // ------------------------------------------------------------ UI / Window / Widget
        { RowKind::Heading, "", L"Frame", "", "container", L"" },
        { RowKind::Catalog, "@frameType", L"Frame type", "frame_types", "container", L"What this is in game." },
        { RowKind::Special, "quicktype", L"Quick type", "quicktype", "level=widget|level=window", L"Fills an empty Widget or Window from a template." },
        { RowKind::Choice, "unit", L"Unit", "player=Player,target=Target,targettarget=Target of Target,focus=Focus,focustarget=Focus Target,pet=Pet,party=Party,raid=Raid,boss=Boss,arena=Arena", "level=widget", L"The unit this Widget follows." },
        { RowKind::Choice, "pack", L"Pack", "none=None,ui=UI,uf=UF Pack,ab=Action Bar Pack,widget=Widget Pack,window=Window Pack,map=Map Pack,chat=Chat Pack,bag=Bag Pack,other=Other", "container", L"Shared containers are grouped into packs." },
        { RowKind::Special, "layouts", L"Layouts", "layouts", "level=ui", L"The same Widgets, arranged in more than one way. Players pick one in game from a drop-down, on the UI's own tab." },
        { RowKind::Text, "author", L"Made by", "", "level=ui", L"Your name as players see it in game: \"Everything by ...\" picks every design of yours in one click." },
        { RowKind::Heading, "", L"In game", "", "container", L"" },
        { RowKind::Check, "blizzard.inactivate", L"Inactivate Blizzard's frame of this type", "1", "container;!level=ui", L"Blizzard's own frame is inactivated (never removed) while this one is used." },
        { RowKind::Choice, "shown", L"Shown", "always=Always,target=With a target,combat=In combat,group=In a group,content=When it has something to show", "container",
          L"When players see it. Widgets such as a flight or crafting bar are only there while they have something to show, unless you choose otherwise." },
        { RowKind::Text, "settings.start", L"Starting settings", "", "container",
          L"Setting keys and their starting values, as key=value; key=value (for example names.class=1; xp.segments=0). Players can change them in game." },
        { RowKind::Text, "settings.fixed", L"Fixed settings", "", "container",
          L"Setting keys players can't change in game (key; key). They keep the starting value and show \"Locked by the designer\". For this frame's own look in game: frame.size, frame.alpha, frame.stack, frame.showWhen, frame.font, frame.textSize, frame.textColor, frame.color, frame.text." },
        { RowKind::Check, "movable", L"Movable in game", "1", "level=window|level=widget", L"Every Window and Widget can be moved in game; never locked to another." },
        { RowKind::Choice, "anchor.point", L"Anchor point", "CENTER=Centre,TOPLEFT=Top left,TOP=Top,TOPRIGHT=Top right,RIGHT=Right,BOTTOMRIGHT=Bottom right,BOTTOM=Bottom,BOTTOMLEFT=Bottom left,LEFT=Left", "level=window|level=widget", L"So UI scale grows and shrinks things from the right place." },
        { RowKind::Special, "anchor.to", L"Anchor to", "anchorto", "level=window|level=widget|level=component", L"What it hangs on: another Window, Widget or Component, or what holds it. The checkmarks say what it takes over from there." },
        { RowKind::Number, "anchor.x", L"Offset X", "-4000;4000;1;0;px", "level=window|level=widget", L"" },
        { RowKind::Number, "anchor.y", L"Offset Y", "-4000;4000;1;0;px", "level=window|level=widget", L"" },
        { RowKind::Choice, "window.size", L"Window size / Stretch", "none=None,fit=Fit (follows the Blizzard window),scroll=Scroll", "level=window", L"Fit: corners keep their shape while the window changes size." },
        { RowKind::Text, "window.skin", L"Skin Blizzard window(s)", "", "level=window", L"Names of Blizzard windows to skin, separated by commas." },
        { RowKind::Check, "window.hideart", L"Hide the window's own background art", "", "level=window", L"" },
        { RowKind::Choice, "raid.when", L"Raid frames shown", "raid=Only in a raid,always=In a party and in a raid", "frame=Raid Frames", L"" },
        { RowKind::Number, "raid.groups", L"Raid groups (5 members each)", "1;8;1;8;", "frame=Raid Frames", L"" },
        { RowKind::Number, "group.column", L"Members per column", "5;40;5;5;", "frame=Raid Frames", L"How many members stand under each other before the next column begins." },
        { RowKind::Number, "ab.buttons", L"Buttons per bar", "1;12;1;12;", "frame=Action Bars", L"The default for its rows." },
        { RowKind::Text, "settings.controls", L"Controls these Windows / Widgets", "", "frame=Settings Window", L"Names separated by commas; empty = all." },
        { RowKind::Catalog, "settings.sections", L"Setting sections", "settings_sections", "frame=Settings Window", L"" },

        // ------------------------------------------------------------ Component kind and role
        { RowKind::Heading, "", L"Component", "", "level=component", L"" },
        { RowKind::Choice, "@action", L"Kind", "0=Visual Component,1=Action Component (bar),2=Blank Action (no picture)", "level=component", L"Action Components are bars: they get a path that fills. A Blank Action is a place to click with nothing to see: only Edit outlines it." },
        { RowKind::Special, "role", L"This Component is", "role", "level=component;!role=blank", L"What it does in game. Its settings follow below." },
        { RowKind::Choice, "ui.part", L"In the UI's settings", "auto=By what it is,none=Nothing,accent=Accent colour,panel=Background,portrait=Portrait,percent=Percentage,numbers=Numbers,details=Guild and place,decor=Decoration", "level=component",
          L"Every UI has its own tab of settings in game. This says which of them changes this Component: players can recolour the accent, fade the backgrounds, and leave the other parts out." },

        // Text
        { RowKind::Heading, "", L"Text", "", "level=component;role=text", L"" },
        { RowKind::MultiText, "text.value", L"Text", "", "level=component;role=text", L"Use {id} tokens for live values." },
        { RowKind::Special, "text.shows", L"Shows", "textshows", "level=component;role=text", L"" },
        { RowKind::Special, "text.add", L"+ Add value to the text", "textadd", "level=component;role=text", L"" },
        { RowKind::Number, "text.size", L"Font size", "6;200;1;14;px", "level=component;role=text|role=questlist|role=fps|role=status|role=ammo|role=threatmeter|role=floattext|role=totems|role=bagspace|role=gold|role=reptracker|role=xphour|role=raidcd|role=dr|role=lockouts|role=notes|role=durability", L"" },
        { RowKind::Choice, "text.align", L"Align", "LEFT=Left,CENTER=Centre,RIGHT=Right", "level=component;role=text", L"" },
        { RowKind::Color, "text.color", L"Colour", "#FFFFFF", "level=component;role=text|role=fps|role=status|role=ammo|role=threatmeter|role=floattext|role=totems|role=bagspace|role=gold|role=reptracker|role=xphour|role=raidcd|role=dr|role=lockouts|role=notes|role=durability", L"" },
        { RowKind::Choice, "text.outline", L"Edge", "OUTLINE=Outline,THICKOUTLINE=Thick outline,NONE=None", "level=component;role=text", L"" },
        { RowKind::Choice, "text.fit", L"Too long for its box", "1=Shrinks until it fits,0=Is cut off", "level=component;role=text", L"A single line of text gets smaller (down to half its size) before anything of it is lost: long names stay readable." },
        { RowKind::Choice, "text.name", L"Names shown as", "setting=Player Name Both,first=Player Name First,last=Player Name Second", "level=component;role=text", L"WoW Forever's characters have two names and both show. Choose one here to show only the first or only the second." },

        // Bar
        { RowKind::Heading, "", L"Bar", "", "action", L"" },
        { RowKind::Catalog, "bar.source", L"Bar shows", "bar_sources", "action", L"What fills the bar." },
        { RowKind::Number, "bar.preview", L"Preview fill", "0;100;1;70;%", "action", L"Only for the Designer's preview." },
        { RowKind::Check, "bar.bg", L"Show the empty bar behind", "1", "action", L"" },
        { RowKind::Choice, "bar.color", L"Colour", "auto=Automatic,static=Static", "action;src=health|src=power", L"Auto health goes green to red; auto resource uses the power type's colour." },
        { RowKind::Check, "bar.segments", L"20 XP segments", "1", "action;xpbar", L"The 20 \"bars\" of a level. Only XP bars have them: 20 or none." },
        { RowKind::Color, "bar.segments.color", L"Segment marks", "#FFFFFF", "action;xpbar;!prop:bar.segments=0", L"The lines between two \"bars\". They lie on top of the bar, never in its own colour." },
        { RowKind::Color, "bar.segments.fifth", L"Every fifth mark", "#FFC93C", "action;xpbar;!prop:bar.segments=0", L"5, 10 and 15 bars: thicker, so the bars are counted at a glance." },
        { RowKind::Check, "bar.heal", L"Incoming heal", "1", "action;src=health", L"" },
        { RowKind::Color, "bar.heal.color", L"Incoming heal colour", "#5FD35F", "action;src=health;!prop:bar.heal=0", L"" },
        { RowKind::Check, "bar.shield", L"Shield", "1", "action;src=health", L"" },
        { RowKind::Color, "bar.shield.color", L"Shield colour", "#E8E8FF", "action;src=health;!prop:bar.shield=0", L"" },
        { RowKind::Check, "bar.lowglow", L"Flashing glow at low health", "", "action;src=health", L"" },
        { RowKind::Number, "bar.lowglow.at", L"Low health at", "1;90;1;25;%", "action;src=health;prop:bar.lowglow=1", L"Changeable in the Addon." },
        { RowKind::Check, "bar.threatglow", L"Flashing glow when a mob turns on you", "", "action;src=health|src=threat", L"" },
        { RowKind::Check, "bar.tickspark", L"Tick spark (next energy / mana tick, 5-second rule)", "", "action;src=playerpower", L"" },
        { RowKind::Check, "bar.lag", L"Lag bar", "1", "action;src=cast", L"" },
        { RowKind::Color, "bar.lag.color", L"Lag colour", "#C83C3C", "action;src=cast;!prop:bar.lag=0", L"" },
        { RowKind::Check, "bar.spark", L"Spark at the fill edge", "", "action", L"" },
        { RowKind::Check, "bar.rested", L"Rested XP", "1", "action;xpbar", L"" },
        { RowKind::Color, "bar.rested.color", L"Rested colour", "#4F7FE0", "action;xpbar;!prop:bar.rested=0", L"" },

        { RowKind::Number, "bar.ease", L"Eases to a new value", "0;5000;50;0;ms", "action;!xpbar", L"Sets off slowly, runs, and slows down when it gets there. 0 = at once." },
        { RowKind::Number, "bar.ease", L"Eases to a new value", "0;5000;50;1000;ms", "action;xpbar", L"Sets off slowly, runs, and slows down when it gets there. 0 = at once." },

        // Portrait
        { RowKind::Choice, "portrait.shape", L"Portrait shape", "circle=Circle,circlesquare=Circle-square,squircle=Squircle,square=Square", "role=portrait", L"" },
        { RowKind::Choice, "portrait.mode", L"Portrait", "auto=Automatic (3D on animated presets; 2D on static ones),3d=Animated (3D),2d=Static (2D)", "role=portrait", L"" },
        // Map
        { RowKind::Choice, "map.shape", L"Map shape", "square=Square,circle=Circle,rounded=Rounded,custom=Custom (this shape)", "role=map|role=minimap", L"" },
        // Update 1 roles (the addon's Extras*.lua)
        { RowKind::Choice, "threatmeter.mode", L"Shows", "target=Threat on your target (the group),global=Your threat on every enemy", "role=threatmeter", L"" },
        { RowKind::Number, "threatmeter.rows", L"Rows", "1;40;1;5;", "role=threatmeter", L"" },
        { RowKind::Number, "combopips.count", L"Pips", "1;10;1;5;", "role=combopips", L"" },
        { RowKind::Choice, "floattext.source", L"Shows", "player=What you take,target=What you deal (to your target)", "role=floattext", L"" },
        { RowKind::Text, "procoverlay.spell", L"Spell", "", "role=procoverlay", L"A spell name or ID; empty: any proc." },
        { RowKind::Text, "mounts.list", L"Mounts and toys", "", "role=mounts", L"Names, comma separated; empty: your favourite mounts." },
        { RowKind::Number, "raidcd.rows", L"Rows", "1;40;1;8;", "role=raidcd", L"" },
        // Action bars
        { RowKind::Choice, "ab.bar", L"Which bar", "1=Bar 1,2=Bar 2,3=Bar 3,4=Bar 4,5=Bar 5,6=Bar 6,7=Bar 7,8=Bar 8,pet=Pet,stance=Stance", "role=actionbar", L"" },
        { RowKind::Number, "ab.buttons", L"Buttons", "1;12;1;12;", "role=actionbar", L"" },
        { RowKind::Number, "ab.rows", L"Rows", "1;12;1;1;", "role=actionbar", L"" },
        // Auras
        { RowKind::Choice, "auras.filter", L"Filter", "auto=Automatic,buffs=Buffs,debuffs=Debuffs", "role=aura", L"" },
        { RowKind::Number, "auras.count", L"Count", "1;40;1;16;", "role=aura", L"" },
        { RowKind::Choice, "unit", L"Unit", "player=Player,target=Target,focus=Focus,pet=Pet", "role=aura", L"" },
        { RowKind::Text, "plugin.kind", L"Plugin part", "", "role=plugin", L"The part's name, as the addon plugin (.fapi) calls it (Plugin.LayerKind)." },
        { RowKind::Choice, "pvpicon.unit", L"Unit", "=The Widget's unit,player=Player,target=Target,targettarget=Target of Target,focus=Focus,pet=Pet,party1=Party member 1,party2=Party member 2,party3=Party member 3,party4=Party member 4", "role=pvpicon", L"Formalize draws the faction's PvP icon here; only its place is yours." },
        { RowKind::Choice, "restedicon.unit", L"Unit", "=The Widget's unit,player=Player,target=Target,targettarget=Target of Target,party1=Party member 1,party2=Party member 2,party3=Party member 3,party4=Party member 4", "role=restedicon", L"The game's own rested art shows here while resting; only its place is yours." },
        { RowKind::Choice, "restedicon.look", L"Look", "animated=Animated,still=Still", "role=restedicon", L"Animated: the game's moving rested art. Still: its still picture." },
        { RowKind::Choice, "auras.look", L"Look", "icons=Icons,bars=Bars", "role=aura", L"" },
        { RowKind::Choice, "auras.back", L"Background", "grow=Grows with the list,each=Behind each one,none=None", "role=aura", L"This Component's own shape as the background. It never stands there empty: with nothing listed nothing shows." },
        // Quests
        { RowKind::Color, "quests.objcolor", L"Objective colour", "#D0D0D0", "role=questlist", L"" },
        { RowKind::Check, "quests.bars", L"Progress bars", "1", "role=questlist", L"" },
        // Button
        { RowKind::Choice, "button.does", L"Button does", "guess=Guess from name,formalize=Formalize settings,gamemenu=Game menu,character=Character,spellbook=Spellbook,talents=Talents,questlog=Quest log,worldmap=World map,social=Social,guild=Guild,groupfinder=Group finder,pvp=PvP,collections=Collections,achievements=Achievements,calendar=Calendar,bags=Bags,macros=Macros,keybindings=Key bindings,help=Help,shop=Shop,close=Close the Window it's in,open=Open a hidden Window,reset=Settings Reset,ok=Settings OK,cancel=Settings Cancel,profile=Load a profile", "role=button|role=blank", L"" },
        { RowKind::Text, "button.opens", L"Opens", "", "role=button|role=blank;prop:button.does=open", L"The name of the hidden Window." },
        { RowKind::Text, "button.profile", L"Profile name", "", "role=button|role=blank;prop:button.does=profile", L"" },
        { RowKind::Choice, "button.area", L"Clicked", "region=All over its shape,line=Along its line only", "role=button|role=blank", L"Along its line: only the drawn line at its width acts, through curves and corners; what it goes round doesn't. A thin line is 8 px wide to click." },
        // Meter
        { RowKind::Choice, "meter.mode", L"Starts with", "damage=Damage,dps=DPS,taken=Damage taken,healing=Healing,hps=HPS,mitigation=Mitigation,utility=Utility,impaired=Impaired,interrupts=Interrupts,control=Crowd control,broken=Crowd control broken", "role=meter", L"" },
        { RowKind::Number, "meter.rows", L"Rows", "1;40;1;8;", "role=meter", L"" },
        // Cooldowns
        { RowKind::Number, "cd.size", L"Icon size", "0;128;1;0;px", "role=cooldowns", L"0 = automatic." },
        { RowKind::Number, "cd.gap", L"Gap between icons", "0;40;1;2;px", "role=cooldowns", L"" },
        // Bag toolbar
        { RowKind::Number, "bag.fontsize", L"Font size", "6;48;1;12;px", "role=bagtools|role=bagmoney|role=bagcurrency", L"" },
        { RowKind::Color, "bag.color", L"Colour", "#FFFFFF", "role=bagtools|role=bagmoney|role=bagcurrency", L"" },
        // Custom code
        { RowKind::Code, "custom.code", L"Lua code", "", "role=custom", L"Runs in the addon's sandbox. Blocked names are refused, naming the line." },
        // Style part
        { RowKind::Choice, "style.part", L"Style part", "panel=panel,inset=inset,titlebar=titlebar,close=close,button=button,button.hover=button.hover,checkbox=checkbox,checkbox.tick=checkbox.tick,slider.track=slider.track,slider.fill=slider.fill,slider.knob=slider.knob,dropdown=dropdown,dropdown.arrow=dropdown.arrow,menu=menu,menu.highlight=menu.highlight,tab=tab,tab.selected=tab.selected,scrollbar.track=scrollbar.track,scrollbar.thumb=scrollbar.thumb,editbox=editbox,slot=slot,slot.border=slot.border,tooltip=tooltip,row=row,row.alt=row.alt", "role=style", L"The look of every control of this kind." },
        { RowKind::Text, "style.corners", L"Corners L,T,R,B", "", "role=style", L"Nine-slice margins in px, e.g. 8,8,8,8." },
        // Control
        { RowKind::Choice, "control.kind", L"Control kind", "toggle=Toggle,slider=Slider,dropdown=Dropdown,tab=Tab,page=Page,scroll=Scroll,list=List,value=Value", "role=control", L"" },
        { RowKind::Catalog, "control.setting", L"Setting", "setting_keys", "role=control", L"" },
        { RowKind::Text, "control.page", L"Page name", "", "role=control", L"" },
        { RowKind::Choice, "control.list", L"List", "tabs=UI + Widgets + Components,ui=UI settings,widgets=Widget settings,components=Component settings,frames=Frames,profiles=Profiles", "role=control;prop:control.kind=list", L"" },
        { RowKind::Choice, "control.part", L"Part", "box=Box,on=On,off=Off,track=Track,fill=Fill,knob=Knob,text=Text,selected=Selected,arrow=Arrow,row=Row", "role=control", L"" },
        { RowKind::Text, "control.choices", L"Choices", "", "role=control;prop:control.kind=dropdown", L"value=Label, separated by commas." },
        { RowKind::Text, "control.shownon", L"Shown on page", "", "role=control", L"" },
        { RowKind::Text, "control.default", L"Starting value", "", "role=control;prop:control.kind=toggle|prop:control.kind=slider|prop:control.kind=dropdown",
          L"The value this setting starts at with this design (empty: Formalize's own). Players can change it in game unless it is fixed." },
        { RowKind::Check, "control.locked", L"Fixed in game", "", "role=control;prop:control.kind=toggle|prop:control.kind=slider|prop:control.kind=dropdown",
          L"For a look that only works one way: shown greyed out in game with a lock and \"Locked by the designer\"." },
        // Collapse
        { RowKind::Choice, "collapse", L"Left out", "none=None,nostance=No stance,nopet=No pet,empty=Empty", "level=component", L"When left out, the Widget shrinks and the Components below move up." },

        // ------------------------------------------------------------ Shape and appearance
        { RowKind::Heading, "", L"Shape", "", "level=component|support", L"" },
        { RowKind::Special, "@shape.kind", L"Make shape", "shapekind", "level=component|support", L"Rebuilds the outline but keeps the box." },
        { RowKind::Choice, "@closed", L"Path", "1=Closed (Region),0=Open (Stroke)", "level=component|support", L"" },
        { RowKind::Check, "@fill.on", L"Fill", "", "level=component|support;!role=blank", L"" },
        { RowKind::Color, "@fill", L"Fill colour", "", "level=component|support;!role=blank;prop:@fill.on=1", L"" },
        { RowKind::Choice, "@grad.type", L"Gradient", "0=None,1=Linear,2=Radial", "level=component|support;!role=blank;prop:@fill.on=1", L"" },
        { RowKind::Special, "@grad.stops", L"Gradient stops", "gradstops", "level=component|support;!role=blank;prop:@fill.on=1;!prop:@grad.type=0", L"Each stop has an offset, a colour and an opacity." },
        { RowKind::Check, "@stroke.on", L"Line", "", "level=component|support;!role=blank", L"" },
        { RowKind::Color, "@stroke", L"Line colour", "", "level=component|support;!role=blank;prop:@stroke.on=1", L"" },
        { RowKind::Special, "@stroke.width", L"Line width", "strokewidth", "level=component|support;hasline", L"" },
        { RowKind::Choice, "@cap", L"Line ends", "0=Rounded,1=Flat,2=Squared,3=Pointed", "level=component|support;hasline", L"" },
        { RowKind::Special, "@copy", L"Copy shape to...", "copyshape", "level=component|support", L"The target keeps its colour, its Component and its top-left corner." },
        { RowKind::Special, "@wave", L"Generators", "generators", "level=component|support", L"Wave generator and spline through points." },
        { RowKind::Heading, "", L"Look", "", "level=component;!role=blank", L"" },
        { RowKind::Choice, "blend", L"Blend mode", "BLEND=Normal,ADD=Add,MOD=Multiply,SCREEN=Screen,ALPHAKEY=Alpha key,DISABLE=Opaque", "level=component;!role=blank", L"" },
        { RowKind::Check, "shadow", L"Drop shadow", "", "level=component;!role=blank", L"" },
        { RowKind::Color, "shadow.color", L"Shadow colour", "#000000", "level=component;!role=blank;prop:shadow=1", L"" },
        { RowKind::Number, "shadow.size", L"Shadow size", "0;40;1;4;px", "level=component;!role=blank;prop:shadow=1", L"" },
        { RowKind::Check, "glow.outer", L"Outer glow", "", "level=component;!role=blank", L"" },
        { RowKind::Color, "glow.outer.color", L"Outer glow colour", "#FFE08A", "level=component;!role=blank;prop:glow.outer=1", L"" },
        { RowKind::Number, "glow.outer.size", L"Outer glow size", "0;40;1;8;px", "level=component;!role=blank;prop:glow.outer=1", L"" },
        { RowKind::Check, "glow.inner", L"Inner glow", "", "level=component;!role=blank", L"" },
        { RowKind::Color, "glow.inner.color", L"Inner glow colour", "#FFFFFF", "level=component;!role=blank;prop:glow.inner=1", L"" },
        { RowKind::Number, "glow.inner.size", L"Inner glow size", "0;40;1;6;px", "level=component;!role=blank;prop:glow.inner=1", L"" },

        // ------------------------------------------------------------ Effects
        { RowKind::Heading, "", L"Effect", "", "level=effect", L"" },
        { RowKind::Choice, "@support", L"Kind", "0=Effect,1=Support Effect", "level=effect", L"A Support Effect has its own shape that helps the Component." },
        { RowKind::Special, "effect.kind", L"Effect", "fxkind", "level=effect;!support", L"Every effect of the VFX menu. Changing it keeps the settings the two share." },
        { RowKind::Channel, "opacity", L"Effect opacity", "0;100;1;100;%", "level=effect", L"0 leaves the Component as it is." },
        { RowKind::Choice, "effect.on", L"Animates on", "bar=The bar's fill,background=The bar's background,both=Both", "level=effect;onbar",
          L"This bar has a background: choose which one the effect works on." },
        { RowKind::Choice, "effect.region", L"Region", "bound=Bound (its Component),unbound=Unbound (the whole screen)", "level=effect;screenfx",
          L"Bound: it plays on the Component it sits in. Unbound: the whole screen flashes or tints." },
        { RowKind::Check, "effect.clip", L"Keep it inside the shape", "", "level=effect;!screenfx", L"Nothing of it shows outside the Component's shape." },
        { RowKind::Heading, "", L"Effect settings", "", "level=effect;!support", L"" },
        { RowKind::Special, "@fx", L"Effect settings", "fxparams", "level=effect;!support", L"" },
        { RowKind::Heading, "", L"Animation", "", "", L"" },
        { RowKind::Choice, "anim.trigger", L"Plays", anim::TriggerChoices(), "",
          L"Always: from the start.\nDuring Event: only while it lasts.\nOn Event: once each time it starts.\nAfter Event: once each time it ends.\n"
          L"Stop On Event: until it happens.\nStop During Event: always, but it halts while the event lasts.\n"
          L"On Command: each time /flz play <name> is typed (or in a macro).\nDuring Toggle: /flz toggle <name> turns it on and off.\n"
          L"Logic: rules of your own, with If, And, Or, Else ..., who they look at, what has to be true and how long it plays." },
        { RowKind::Choice, "anim.event", L"Event", anim::EventChoices(),
          "prop:anim.trigger=during|prop:anim.trigger=event|prop:anim.trigger=after|prop:anim.trigger=stopon|prop:anim.trigger=stopduring", L"" },
        { RowKind::Text, "anim.spell", L"Spell (empty = any)", "",
          "prop:anim.trigger=during|prop:anim.trigger=event|prop:anim.trigger=after|prop:anim.trigger=stopon|prop:anim.trigger=stopduring;prop:anim.event=casting|prop:anim.event=", L"Only casts of this spell count." },
        { RowKind::Text, "anim.command", L"Command name", "", "prop:anim.trigger=command|prop:anim.trigger=toggle", L"Typed in game after /flz play or /flz toggle. Letters, digits and - only." },
        { RowKind::Special, "anim.logic", L"Rules", "logic", "prop:anim.trigger=logic", L"" },
        { RowKind::Choice, "anim.mode", L"Makes them", "=Endless (all the time),continuous=Continuous (from start to end),loop=Loop (start to end, again and again)", "level=effect;particlefx;!support",
          L"Endless: keeps making them. Continuous: from its start to its end, and the last ones live out. Loop: that part over and over." },
        { RowKind::Number, "anim.start", L"Start", "0;86400000;10;0;ms", "level=effect;particlefx;!support;prop:anim.mode=continuous|prop:anim.mode=loop", L"When the first ones appear, counted from the moment the Effect begins." },
        { RowKind::Number, "anim.end", L"End", "0;86400000;10;2000;ms", "level=effect;particlefx;!support;prop:anim.mode=continuous|prop:anim.mode=loop", L"When no more are made. 0: never." },
        { RowKind::Choice, "anim.mode", L"Repeats", "once=Once,loop=Loop,continuous=Continuous,endless=Endless", "!level=effect",
          L"Loop: repeats between its start and end. Continuous: runs on. Endless: loops a timed part and keeps going." },
    };
    return rows;
}

const std::vector<PropRow>& OptionRows() {
    FZ_TRACE();
    static const std::vector<PropRow> rows = {
        { RowKind::Heading, "", L"Look", "", "", L"" },
        { RowKind::Special, "opt.theme", L"Theme", "theme", "", L"Dark (default), Light, Vivid, Muted, Faded or Custom colours." },
        { RowKind::Special, "opt.accent", L"Custom accent", "accent", "", L"Used by the Custom theme." },
        { RowKind::Heading, "", L"Grid", "", "", L"" },
        { RowKind::Check, "opt.snap", L"Grid Snap", "", "", L"Hold Shift to place freely." },
        { RowKind::Number, "opt.snapW", L"Snap Width", "0;100;1;10;px", "", L"0 = off." },
        { RowKind::Number, "opt.snapH", L"Snap Height", "0;100;1;10;px", "", L"0 = off." },
        { RowKind::Check, "opt.link", L"Link Width / Height", "", "", L"" },
        { RowKind::Number, "opt.tolerance", L"Snap tolerance", "0;20;1;3;px", "", L"How close the pointer must be to a mark you can see to be pulled onto it. In between, it goes to the nearest step." },
        { RowKind::Heading, "", L"Editing", "", "", L"" },
        { RowKind::Check, "opt.solo", L"Hide others while editing", "", "", L"" },
        { RowKind::Check, "opt.fitPage", L"Fit the UI to the aspect ratio", "", "", L"Another aspect ratio moves the UI and changes its size to fit, in all of its layouts. Off: only the page changes." },
        { RowKind::Check, "opt.guides", L"Recommended sizes beside the page", "", "", L"Outlines left of the page, one for every type of Widget, as large as it usually is. They are only guides: never exported." },
        { RowKind::Check, "opt.help", L"Help bubbles", "", "", L"Shown after about half a second." },
        { RowKind::Check, "opt.profiling", L"Profiling (writes timings to the log)", "", "", L"" },
        { RowKind::Heading, "", L"Shortcuts", "", "", L"" },
        { RowKind::Special, "opt.keys", L"Shortcuts", "keys", "", L"Click a key, then press the new one. Esc keeps the old one, Backspace leaves it without a key." },
        { RowKind::Heading, "", L"Plugins", "", "", L"" },
        { RowKind::Special, "opt.plugins", L"Plugin manager", "plugins", "", L"Turn plugins on and off; a faulty plugin is switched off instead of crashing." },
        { RowKind::Heading, "", L"Files", "", "", L"" },
        { RowKind::Special, "opt.assoc", L"File icons", "assoc", "", L"Associates .fpf and the other Formalize files with this Designer (no installer)." },
        { RowKind::Special, "opt.reports", L"Reports", "reports", "", L"Opens the report log in Support Files\\Logs." },
    };
    return rows;
}

} // namespace fz
