#include "Data/EffectParams.h"
#include "Anim/Keyframes.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>
#include <map>

namespace fz::fxp {

namespace {

// kinds | key | label | type | spec | when
//   num, angle  lo;hi;step;default;unit      check  1 or nothing      choice  value=Label,... (first = default)
//   color       #RRGGBB                      centre, component        (nothing)
const char* kTable = R"FX(
blur.box|fx.radius|Blur radius|num|0;5000;1;10;px|
blur.box|fx.iterations|Iterations|num|1;50;1;1;|
blur.box,blur.gaussian,blur.fast|fx.dims|Blur dimensions|choice|both=Horizontal and vertical,h=Horizontal,v=Vertical|
blur.box|fx.repeat|Repeat edge section|check||
blur.gaussian,blur.fast|fx.blur|Blurriness|num|0;5000;1;10;px|
blur.fast|fx.repeat|Repeat edges|check||
blur.directional|fx.dir|Direction|angle|0;360;1;90;deg|
blur.directional|fx.length|Blur length|num|0;5000;1;30;px|
blur.radial,blur.radialfast|fx.cx|Center|centre||
blur.radial|fx.amount|Amount|num|0;5000;1;15;|
blur.radial|fx.type|Type|choice|spin=Spin,zoom=Zoom,wave=Wave|
blur.radial|fx.seed|Seed|num|0;99999;1;1;|fx.type=wave
blur.radial|fx.modradius|Modulation radius|num|0;5000;1;40;px|fx.type=wave
blur.radial|fx.modint|Modulation intensity|num|0;5000;1;20;|fx.type=wave
blur.radial|fx.moddiron|Use modulation direction|check|1|fx.type=wave
blur.radial|fx.moddir|Modulation direction|angle|0;360;1;0;deg|fx.type=wave
blur.radial|fx.aa|Antialiasing|choice|medium=Medium,low=Low,high=High,extreme=Extreme|
blur.radialfast|fx.amount|Amount|num|0;5000;1;50;|
blur.radialfast|fx.zoom|Zoom|choice|standard=Standard,bright=Brightest,dark=Darkest|
blur.radialfast|fx.blend|Blend mode|choice|opaque=Opaque,add=Add,sub=Subtract,mul=Multiply,key=Alpha key,screen=Screen|
glow|fx.basedon|Based on|choice|alpha=Alpha Channels,color=Color Channels|
glow|fx.threshold|Threshold|num|0;100;1;0;%|
glow|fx.radius|Radius|num|0;1000;1;20;px|
glow|fx.intensity|Intensity|num|0;100;0.1;1.5;|
glow|fx.composite|Composite original|choice|above=Above,behind=Behind,none=None|
glow|fx.blend|Blend mode|choice|add=Add,sub=Subtract,mul=Multiply,key=Alpha key,opaque=Opaque,screen=Screen|
glow|fx.colors|Glow colors|choice|original=Original,red=Red,green=Green,blue=Blue,purple=Purple,teal=Teal,yellow=Yellow,ab=A and B colors,map=Arbitrary Map (Effect Support)|
glow|fx.looping|Color looping|choice|abcba=Triangle A > B > C > A (Standard),sawab=Sawtooth A > B,sawba=Sawtooth B > A,bcab=Triangle B > C > A > B,cbac=Triangle C > B > A > C,acba=Triangle A > C > B > A,bacb=Triangle B > A > C > B,cabc=Triangle C > A > B > C|fx.colors=ab
glow|fx.loops|Color loops|num|1;100;0.1;1;|fx.colors=ab
glow|fx.phase|Color phase|angle|0;360;1;0;deg|fx.colors=ab
glow|fx.mid|A & B midpoint|num|0;100;1;50;%|fx.colors=ab
glow|fx.colora|Color A|color|#FFFFFF|fx.colors=ab
glow|fx.colorb|Color B|color|#4ABBFF|fx.colors=ab
glow|fx.colorc|Color C|color|#7048FF|fx.looping=abcba/bcab/cbac/acba/bacb/cabc
glow|fx.dims|Glow dimensions|choice|both=Horizontal and vertical,h=Horizontal,v=Vertical|
shadow|fx.blend|Blend mode|choice|opaque=Opaque,add=Add,sub=Subtract,mul=Multiply,key=Alpha key,screen=Screen|
shadow|effect.color|Color|color|#000000|
shadow|fx.opacity|Opacity|num|0;100;1;75;%|
shadow|fx.angle|Angle|angle|0;360;1;135;deg|
shadow|fx.distance|Distance|num|0;100;0.5;5;px|
shadow|fx.spread|Spread|num|0;100;1;0;%|
shadow|fx.size|Size|num|0;100;1;5;px|
shadow|fx.noise|Noise|num|0;100;1;0;%|
tint|fx.black|Map black to|color|#000000|
tint|fx.white|Map white to|color|#4AFFFF|
tint|fx.amount|Amount to tint|num|0;100;1;100;%|
huesat|fx.colorize|Colorize|check||
huesat|fx.hue|Master hue|num|-180;180;1;60;deg|
huesat|fx.sat|Master saturation|num|-100;100;1;0;|
huesat|fx.light|Master lightness|num|-100;100;1;0;|
huesat|fx.cycle|Hue turns per second|num|-10;10;0.05;0;|
levels|fx.channel|Channel|choice|rgb=RGB,r=Red,g=Green,b=Blue,a=Alpha|
levels|fx.inblack|Input black|num|0;255;1;0;|
levels|fx.inwhite|Input white|num|0;255;1;200;|
levels|fx.gamma|Gamma|num|0.1;10;0.01;1;|
levels|fx.outblack|Output black|num|0;255;1;0;|
levels|fx.outwhite|Output white|num|0;255;1;255;|
gradientmap|fx.colora|Shadows|color|#1A0B3D|
gradientmap|fx.colorb|Midtones|color|#E04AFF|
gradientmap|fx.colorc|Highlights|color|#FFFFFF|
gradientmap|fx.mid|Midpoint|num|1;99;1;50;%|
gradientmap|fx.amount|Amount|num|0;100;1;100;%|
wave|fx.type|Wave type|choice|sine=Sine,square=Square,triangle=Triangle,saw=Sawtooth,circle=Circle,semi=Semicircle,uncircle=Uncircle,noise=Noise,smooth=Smooth noise|
wave|fx.height|Wave height|num|-500;500;0.5;6;px|
wave|fx.width|Wave width|num|1;2000;1;60;px|
wave|fx.dir|Direction|angle|0;360;1;90;deg|
wave|fx.speed|Wave speed|num|-100;100;0.1;1;|
wave,displace|fx.pin|Pinning|choice|none=None,all=All edges,centre=Center,left=Left edge,top=Top edge,right=Right edge,bottom=Bottom edge|
wave,ripple|fx.phase|Phase|angle|0;360;1;0;deg|
wave|fx.aa|Antialiasing|choice|low=Low,medium=Medium,high=High|
twirl|fx.angle|Angle|num|-3600;3600;1;90;deg|
twirl|fx.radius|Twirl radius|num|0;200;1;60;%|
twirl,bulge,ripple,iris|fx.cx|Center|centre||
twirl|fx.turn|Turns back and forth per second|num|0;10;0.05;0.25;|
bulge|fx.rx|Horizontal radius|num|0;4000;1;80;px|
bulge|fx.ry|Vertical radius|num|0;4000;1;80;px|
bulge|fx.height|Bulge height|num|-4;4;0.05;1;|
bulge|fx.taper|Taper radius|num|0;255;1;0;px|
bulge|fx.pinall|Pin all edges|check||
ripple|fx.radius|Radius|num|0;100;1;100;%|
ripple|fx.type|Type of conversion|choice|asym=Asymmetric,sym=Symmetric|
ripple|fx.speed|Wave speed|num|-15;15;0.1;1;|
ripple|fx.width|Wave width|num|2;400;1;30;px|
ripple|fx.height|Wave height|num|0;400;0.5;5;px|
displace|fx.type|Displacement|choice|turbulent=Turbulent,bulge=Bulge,twist=Twist,smoother=Turbulent smoother,h=Horizontal displacement,v=Vertical displacement|
displace|fx.amount|Amount|num|0;1000;1;25;|
displace|fx.size|Size|num|2;1000;1;60;px|
displace|fx.complexity|Complexity|num|1;10;1;2;|
displace|fx.evolution|Evolution|num|0;36000;1;0;deg|
displace|fx.speed|Evolution speed|num|-10;10;0.05;1;|
displace|fx.seed|Seed|num|0;99999;1;0;|
gen.gradient|fx.colora|Start color|color|#4ABBFF|
gen.gradient|fx.colorb|End color|color|#7048FF|
gen.gradient|fx.sx|Start of ramp X|num|-100;200;1;0;%|
gen.gradient|fx.sy|Start of ramp Y|num|-100;200;1;50;%|
gen.gradient|fx.ex|End of ramp X|num|-100;200;1;100;%|
gen.gradient|fx.ey|End of ramp Y|num|-100;200;1;50;%|
gen.gradient|fx.type|Ramp shape|choice|linear=Linear ramp,radial=Radial ramp|
gen.gradient|fx.scatter|Ramp scatter|num|0;512;1;0;|
gen.gradient|fx.mix|Blend with original|num|0;100;1;0;%|
noise|fx.amount|Amount of noise|num|0;100;1;25;%|
noise|fx.color|Use color noise|check||
noise|fx.clip|Clip result values|check|1|
noise|fx.size|Grain size|num|1;50;1;1;px|
noise|fx.fps|Changes per second|num|0;60;1;12;|
fractal|fx.type|Fractal type|choice|basic=Basic,turbsmooth=Turbulent smooth,turbbasic=Turbulent basic,turbsharp=Turbulent sharp,dynamic=Dynamic,max=Max,strings=Strings,cloudy=Cloudy|
fractal|fx.invert|Invert|check||
fractal|fx.contrast|Contrast|num|0;1000;1;120;|
fractal|fx.brightness|Brightness|num|-200;200;1;0;|
fractal|fx.scale|Scale|num|1;2000;1;100;%|
fractal|fx.rotation|Rotation|angle|0;360;1;0;deg|
fractal|fx.ox|Offset turbulence X|num|-4000;4000;1;0;px|
fractal|fx.oy|Offset turbulence Y|num|-4000;4000;1;0;px|
fractal|fx.complexity|Complexity|num|1;12;1;5;|
fractal|fx.subinf|Sub influence|num|0;200;1;70;%|
fractal|fx.subscale|Sub scaling|num|10;200;1;56;%|
fractal|fx.evolution|Evolution|num|0;36000;1;0;deg|
fractal|fx.speed|Evolution speed|num|-10;10;0.05;1;|
fractal|fx.seed|Random seed|num|0;99999;1;0;|
fractal|effect.color|Color|color|#FFFFFF|
fractal|fx.opacity|Opacity|num|0;100;1;60;%|
fractal|fx.blend|Blend mode|choice|screen=Screen,opaque=Opaque,add=Add,sub=Subtract,mul=Multiply,key=Alpha key|
gen.stroke|effect.color|Color|color|#FFFFFF|
gen.stroke|fx.size|Brush size|num|0;200;0.5;4;px|
gen.stroke|fx.hard|Brush hardness|num|0;100;1;80;%|
gen.stroke|fx.opacity|Opacity|num|0;100;1;100;%|
gen.stroke|fx.start|Start|num|0;100;0.1;0;%|
gen.stroke|fx.end|End|num|0;100;0.1;25;%|
gen.stroke|fx.travel|Rounds per second|num|-10;10;0.05;0.5;|
gen.stroke|fx.spacing|Spacing|num|0;100;1;0;%|
gen.stroke|fx.style|Paint style|choice|original=On original image,transparent=On transparent,reveal=Reveal original image|
beam|fx.sx|Starting point X|num|-100;200;1;0;%|
beam|fx.sy|Starting point Y|num|-100;200;1;50;%|
beam|fx.ex|Ending point X|num|-100;200;1;100;%|
beam|fx.ey|Ending point Y|num|-100;200;1;50;%|
beam|fx.length|Length|num|0;100;1;35;%|
beam|fx.auto|Shoots by itself|check|1|
beam|fx.speed|Shots per second|num|0.05;20;0.05;1;|fx.auto=1
beam|fx.time|Time|num|0;100;0.5;50;%|fx.auto=
beam|fx.thick0|Starting thickness|num|0;200;0.5;4;px|
beam|fx.thick1|Ending thickness|num|0;200;0.5;10;px|
beam|fx.soft|Softness|num|0;100;1;50;%|
beam|fx.inside|Inside color|color|#FFFFFF|
beam|effect.color|Outside color|color|#FF3030|
beam|fx.over|Composite on original|check|1|
lightning|fx.sx|Start point X|num|-100;200;1;0;%|
lightning|fx.sy|Start point Y|num|-100;200;1;50;%|
lightning|fx.ex|End point X|num|-100;200;1;100;%|
lightning|fx.ey|End point Y|num|-100;200;1;50;%|
lightning|fx.segments|Segments|num|2;200;1;14;|
lightning|fx.amp|Amplitude|num|0;200;0.5;14;px|
lightning|fx.detail|Detail level|num|0;8;1;2;|
lightning|fx.branch|Branching|num|0;1;0.01;0.25;|
lightning|fx.speed|Speed|num|0;60;0.5;10;|
lightning|fx.width|Width|num|0.5;100;0.5;8;px|
lightning|fx.core|Core width|num|0;1;0.01;0.3;|
lightning|effect.color|Outside color|color|#4A7BFF|
lightning|fx.inside|Inside color|color|#FFFFFF|
lightning|fx.seed|Random seed|num|0;99999;1;1;|
lightning|fx.blend|Blending mode|choice|add=Add,opaque=Opaque,screen=Screen|
particles|fx.rate|Birth rate|num|0;2000;1;40;/s|
burst|fx.count|Particles per burst|num|1;2000;1;60;|
burst|fx.every|Time between bursts|num|0.05;60;0.05;1.5;s|
particles,burst|fx.life|Longevity|num|0.05;30;0.05;1.2;s|
particles,burst|fx.cx|Producer|centre||
particles,burst|fx.area|Born|choice|box=Round the producer,shape=Anywhere inside the Component|
particles,burst|fx.rx|Producer radius X|num|0;4000;1;20;px|fx.area=box
particles,burst|fx.ry|Producer radius Y|num|0;4000;1;4;px|fx.area=box
particles,burst|fx.velocity|Velocity|num|0;4000;1;60;px/s|
particles|fx.dir|Direction|angle|0;360;1;0;deg|
particles|fx.spread|Direction spread|num|0;360;1;60;deg|
particles,burst,sparks|fx.gravity|Gravity|num|-4000;4000;1;40;px/s2|
particles,burst|fx.drag|Resistance|num|0;100;1;10;%|
particles,burst|fx.kind|Particle type|choice|soft=Faded sphere,circle=Circle,star=Star,square=Square,streak=Line|
particles,burst,sparks,rain|fx.graphic|Own graphic (Support Effect)|support||
particles,burst|fx.graphictint|Own graphic colors|choice|own=As drawn,tint=Birth and death color|
particles,burst|fx.size0|Birth size|num|0;400;0.5;4;px|
particles,burst|fx.size1|Death size|num|0;400;0.5;1;px|
particles,burst|fx.vary|Size variation|num|0;100;1;0;%|
particles,burst|fx.tilt|Random turn at birth|num|0;360;1;360;deg|
particles,burst|fx.turnspeed|Turning speed|num|-1440;1440;1;115;deg/s|
particles,burst|effect.color|Birth color|color|#FFF2B0|
particles,burst|fx.colorb|Death color|color|#FF5A1F|
particles,burst|fx.opacity|Max opacity|num|0;100;1;100;%|
particles,burst|fx.fadein|Fades in over|num|0;100;1;0;%|
particles,burst|fx.fadeout|Fades out over|num|0;100;1;40;%|
particles,burst|fx.twinkle|Twinkle|num|0;100;1;0;%|
particles,burst|fx.halo|Glow round it|num|0;100;1;0;%|
particles,burst,sparks|fx.seed|Random seed|num|0;99999;1;0;|
particles,burst,sparks,trail|fx.blend|Blend mode|choice|add=Add,opaque=Opaque,screen=Screen|
trail|fx.count|Trails|num|1;50;1;1;|
trail|fx.speed|Rounds per second|num|-20;20;0.05;0.4;|
trail|fx.length|Tail length|num|1;100;1;25;%|
trail|fx.size|Size|num|0.5;200;0.5;5;px|
trail|fx.taper|Taper|num|0;100;1;100;%|
trail|effect.color|Head color|color|#FFFFFF|
trail|fx.colorb|Tail color|color|#4ABBFF|
rain|fx.type|Falls as|choice|rain=Rain,snow=Snow|
rain|fx.amount|Amount|num|0;2000;1;120;|
rain|fx.speed|Speed|num|0;5000;1;300;px/s|
rain|fx.angle|Fall angle|num|-80;80;1;8;deg|
rain|fx.size|Drop / flake size|num|0.5;100;0.5;1.5;px|
rain|fx.length|Drop length|num|1;400;1;14;px|fx.type=rain
rain|fx.wind|Sway|num|0;400;1;10;px|fx.type=snow
rain|fx.depth|Depth|num|0;100;1;50;%|
rain|effect.color|Color|color|#CFE6FF|
rain|fx.opacity|Opacity|num|0;100;1;70;%|
rain|fx.seed|Random seed|num|0;99999;1;0;|
sparks|fx.rate|Sparks per second|num|0;2000;1;50;/s|
sparks|fx.life|Longevity|num|0.05;30;0.05;0.6;s|
sparks|fx.cx|Producer|centre||
sparks|fx.velocity|Velocity|num|0;4000;1;160;px/s|
sparks|fx.dir|Direction|angle|0;360;1;0;deg|
sparks|fx.spread|Direction spread|num|0;360;1;120;deg|
sparks|fx.length|Spark length|num|1;200;1;10;px|
sparks|fx.size|Width|num|0.5;50;0.5;1.5;px|
sparks|effect.color|Birth color|color|#FFFFFF|
sparks|fx.colorb|Death color|color|#FF9A2E|
wipe,dissolve,iris,blinds|fx.auto|Plays by itself|check|1|
wipe,dissolve,iris,blinds|fx.duration|Transition time|num|0.05;600;0.05;1;s|fx.auto=1
wipe,dissolve,iris,blinds|fx.hold|Time in between|num|0;600;0.05;0.6;s|fx.auto=1
wipe,dissolve,iris,blinds|fx.done|Transition completion|num|0;100;0.5;50;%|fx.auto=
wipe|fx.angle|Wipe angle|angle|0;360;1;90;deg|
wipe,iris,blinds,dissolve|fx.feather|Feather|num|0;1000;1;10;px|
dissolve|fx.bw|Block width|num|1;400;1;4;px|
dissolve|fx.bh|Block height|num|1;400;1;4;px|
dissolve|fx.seed|Random seed|num|0;99999;1;0;|
iris|fx.points|Iris points|num|3;64;1;32;|
iris|fx.inner|Inner radius|num|10;100;1;100;%|
iris|fx.rotation|Rotation|angle|0;360;1;0;deg|
blinds|fx.dir|Direction|angle|0;360;1;0;deg|
blinds|fx.width|Width|num|2;2000;1;20;px|
mosaic|fx.nx|Horizontal blocks|num|1;4000;1;24;|
mosaic|fx.ny|Vertical blocks|num|1;4000;1;6;|
mosaic|fx.sharp|Sharp colors|check||
posterize|fx.levels|Level|num|2;255;1;4;|
edges|fx.invert|Invert|check|1|
edges,emboss|fx.mix|Blend with original|num|0;100;1;0;%|
emboss|fx.dir|Direction|angle|0;360;1;45;deg|
emboss|fx.relief|Relief|num|0;50;0.5;2;px|
emboss|fx.contrast|Contrast|num|0;1000;1;150;|
echo|fx.time|Echo time|num|-5000;5000;1;-80;ms|
echo|fx.count|Number of echoes|num|0;50;1;5;|
echo|fx.start|Starting intensity|num|0;1;0.01;1;|
echo|fx.decay|Decay|num|0;1;0.01;0.65;|
echo|fx.op|Echo operator|choice|back=Composite in back,front=Composite in front,add=Add,max=Maximum,screen=Screen|
time.trails|fx.time|Trail time|num|10;10000;10;400;ms|
time.trails|fx.count|Samples|num|2;60;1;16;|
time.trails|fx.opacity|Trail opacity|num|0;100;1;50;%|
posterizetime|fx.fps|Frame rate|num|0.5;99;0.5;8;fps|
matte|fx.layer|Matte Component|component||
matte|fx.type|Matte|choice|alpha=Alpha matte,alphainv=Alpha inverted matte,luma=Luma matte,lumainv=Luma inverted matte|
pulse|effect.speed|Speed|num|1;400;1;100;%|
pulse|fx.amount|Amount|num|0;200;1;8;%|
flash|effect.speed|Speed|num|1;400;1;100;%|
flash|fx.low|Lowest opacity|num|0;100;1;30;%|
pulse,flash,fade|fx.follow|Strength follows|choice|none=Nothing (always full),health=Health falling,power=Resource falling|
pulse,flash,fade|fx.fstart|Begins below|num|0;100;1;100;%|fx.follow=health/power
pulse,flash,fade|fx.ffull|Full strength at|num|0;100;1;20;%|fx.follow=health/power
fade|effect.speed|Speed|num|1;400;1;100;%|
fade|fx.low|Lowest opacity|num|0;100;1;0;%|
flash,fade|effect.color|Screen color|color|#FFFFFF|effect.region=unbound
spin|effect.speed|Speed|num|1;400;1;100;%|
spin|fx.back|Counter-clockwise|check||
shine|effect.speed|Speed|num|1;400;1;100;%|
shine|effect.color|Color|color|#FFFFFF|
shine|fx.width|Width|num|1;1000;1;30;px|
shine|fx.angle|Angle|num|-89;89;1;20;deg|
shine|fx.soft|Softness|num|0;100;1;100;%|
shine|fx.intensity|Intensity|num|0;400;1;80;%|
shine|fx.pause|Pause between|num|0;60;0.1;1;s|
)FX";

// Older kinds and what they are today.
std::string Today(const std::string& kind) {
    if (kind == "glow.outer" || kind == "glow.inner" || kind.empty()) return "glow";
    return kind;
}

std::map<std::string, std::vector<Param>> Build() {
    FZ_TRACE();
    std::map<std::string, std::vector<Param>> out;
    for (const std::string& line : Split(kTable, '\n')) {
        std::vector<std::string> f = Split(line, '|');
        if (f.size() < 5 || f[0].empty()) continue;
        Param p;
        p.key = f[1];
        p.label = Widen(f[2]);
        const std::string& type = f[3];
        const std::string& spec = f[4];
        if (f.size() > 5) p.when = Trim(f[5]);
        if (type == "num" || type == "angle") {
            p.kind = type == "num" ? Kind::Number : Kind::Angle;
            std::vector<std::string> n = Split(spec, ';');
            p.lo = ParseNumber(n[0], 0); p.hi = ParseNumber(n[1], 100); p.step = ParseNumber(n[2], 1); p.def = ParseNumber(n[3], 0);
            if (n.size() > 4) p.unit = n[4] == "deg" ? L"\u00B0" : n[4] == "px/s2" ? L"px/s\u00B2" : Widen(n[4]);
        } else if (type == "check") { p.kind = Kind::Check; p.sdef = spec; }
        else if (type == "choice") { p.kind = Kind::Choice; p.choices = spec; p.sdef = spec.substr(0, spec.find('=')); }
        else if (type == "color") { p.kind = Kind::Color; p.sdef = spec; }
        else if (type == "centre") { p.kind = Kind::Centre; p.lo = -200; p.hi = 300; p.step = 0.5; p.def = 50; p.unit = L"%"; }
        else if (type == "component") p.kind = Kind::Component;
        else if (type == "support") p.kind = Kind::Support;
        for (const std::string& k : Split(f[0], ',')) {
            out[k].push_back(p);
            if (p.kind == Kind::Centre) {   // two numbers under the picture
                Param x = p; x.kind = Kind::Number; x.key = "fx.cx"; x.label = p.label + L" X"; out[k].push_back(x);
                x.key = "fx.cy"; x.label = p.label + L" Y"; out[k].push_back(x);
                out[k][out[k].size() - 3].key = "fx.centre";
            }
        }
    }
    // Every Effect that makes a picture can be moved, scaled and turned; the others play the Component itself.
    for (auto& kv : out) {
        std::vector<Param>& list = kv.second;
        if (!Placed(kv.first)) continue;
        const auto add = [&](const char* key, const wchar_t* label, double lo, double hi, double step, double def, const wchar_t* unit) {
            Param p;
            p.key = key; p.label = label; p.lo = lo; p.hi = hi; p.step = step; p.def = def; p.unit = unit;
            list.push_back(p);
        };
        add("fx.movex", L"Move X", -5000, 5000, 1, 0, L"px");
        add("fx.movey", L"Move Y", -5000, 5000, 1, 0, L"px");
        add("fx.movescale", L"Effect scale", 1, 1000, 1, 100, L"%");
        add("fx.moveturn", L"Effect rotation", -36000, 36000, 1, 0, L"\u00B0");
    }
    return out;
}

const std::map<std::string, std::vector<Param>>& Table() {
    static const std::map<std::string, std::vector<Param>> t = Build();
    return t;
}

const Param* Find(const Node* fx, const std::string& key) {
    for (const Param& p : For(fx->Prop("effect.kind", "glow"))) if (p.key == key) return &p;
    return nullptr;
}

} // namespace

bool Placed(const std::string& kind) {
    static const char* const own[] = { "pulse", "flash", "fade", "spin", "echo", "time.trails", "posterizetime", "matte" };
    return std::none_of(std::begin(own), std::end(own), [&](const char* k) { return kind == k; });
}

const std::vector<Param>& For(const std::string& kind) {
    static const std::vector<Param> none;
    auto it = Table().find(Today(kind));
    return it == Table().end() ? none : it->second;
}

bool Shown(const Node* fx, const Param& p) {
    if (p.when.empty()) return true;
    const size_t eq = p.when.find('=');
    const std::string key = p.when.substr(0, eq);
    const Param* q = Find(fx, key);
    std::string cur = fx->Prop(key);
    if (q && !fx->props.count(key)) cur = q->sdef;
    if (cur == "0") cur.clear();
    if (q && !Shown(fx, *q)) return false;
    for (const std::string& v : Split(p.when.substr(eq + 1), '/')) if (cur == v) return true;
    return p.when.size() == eq + 1 && cur.empty();
}

double Num(const Node* fx, const std::string& key, double ms) {
    const Param* p = Find(fx, key);
    const double def = fx->PropNum(key, p ? p->def : 0);
    auto it = fx->props.find("anim." + anim::ChannelOf(key));
    double v = def;
    if (it != fx->props.end() && !it->second.empty()) v = anim::Evaluate(anim::Read(fx, anim::ChannelOf(key)), anim::LocalTime(fx, ms), def);
    return p ? std::clamp(v, p->lo, p->hi) : v;
}

std::string Str(const Node* fx, const std::string& key) {
    auto it = fx->props.find(key);
    if (it != fx->props.end() && !it->second.empty()) return it->second;
    const Param* p = Find(fx, key);
    return p ? p->sdef : "";
}

bool On(const Node* fx, const std::string& key) {
    auto it = fx->props.find(key);
    if (it != fx->props.end() && !it->second.empty()) return it->second == "1" || it->second == "true";
    const Param* p = Find(fx, key);
    return p && p->sdef == "1";
}

const char* Library() {
    return
        "Blur/Box blur|blur.box,Blur/Gaussian blur|blur.gaussian,Blur/Directional blur|blur.directional,Blur/Radial blur|blur.radial,"
        "Blur/Radial fast blur|blur.radialfast,Blur/Fast blur|blur.fast,"
        "Glow and shadow/Glow|glow,Glow and shadow/Drop shadow|shadow,"
        "Colour/Tint|tint,Colour/Hue and saturation|huesat,Colour/Levels|levels,Colour/Gradient map|gradientmap,"
        "Distort/Wave|wave,Distort/Twirl|twirl,Distort/Bulge|bulge,Distort/Ripple|ripple,Distort/Displacement|displace,"
        "Generate/Gradient|gen.gradient,Generate/Noise|noise,Generate/Fractal|fractal,Generate/Stroke|gen.stroke,Generate/Beam|beam,Generate/Lightning|lightning,"
        "Particles/Emitter|particles,Particles/Burst|burst,Particles/Trails|trail,Particles/Rain and snow|rain,Particles/Sparks|sparks,"
        "Transitions/Wipe|wipe,Transitions/Dissolve|dissolve,Transitions/Iris|iris,Transitions/Venetian blinds|blinds,"
        "Stylize/Mosaic|mosaic,Stylize/Posterize|posterize,Stylize/Find edges|edges,Stylize/Emboss|emboss,"
        "Time/Echo|echo,Time/Trails|time.trails,Time/Posterize time|posterizetime,"
        "Masks/Track matte|matte,"
        "Simple/Pulse|pulse,Simple/Flash|flash,Simple/Shine|shine,Simple/Fade|fade,Simple/Spin|spin";
}

std::wstring LabelOf(const std::string& kind) {
    const std::string k = Today(kind);
    for (auto& e : Split(Library(), ',')) {
        auto kv = Split(e, '|');
        if (kv.size() == 2 && kv[1] == k) return Widen(kv[0].substr(kv[0].find('/') + 1));
    }
    return Widen(kind);
}

std::vector<std::string> Kinds() {
    std::vector<std::string> v;
    for (auto& kv : Table()) v.push_back(kv.first);
    v.push_back("glow.outer");
    v.push_back("glow.inner");
    return v;
}

} // namespace fz::fxp
