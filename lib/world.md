# world — 3D: shapes, light and a camera

```cabby
use world
```

A world is a window looking into a place in three dimensions: **shapes**
(boxes, balls, planes, cylinders, cones and wedges), colored or with pictures on
them, lit by the **sun**, the light all round, and **lamps**, and seen by
a **camera**. It runs as a [game](game.md) does: `build` adds what's in
it, and the handler given to `on_frame` runs 60 times a second, moving
things a little and looking at the keys. The world is drawn again after
every frame.

Underneath is OpenGL, through SDL 3, so the world library needs SDL 3
installed (`sdl3` on Arch, `libsdl3-dev` on Debian, `brew install sdl3` on
a Mac), as gui and game do, and nothing else: the graphics card's OpenGL
is found when the window opens. Where there isn't one, Cabby draws the
world itself, more slowly.

Tutorials 89 and 90, and chapters 89 and 90 of the manual, are a first
walk through it. This page is the complete reference.

* [A world](#a-world)
* [Where things are](#where-things-are)
* [world.window](#worldwindow)
* [world.shape](#worldshape)
* [Models from Blender](#models-from-blender)
* [Light](#light)
* [The camera](#the-camera)
* [Touching](#touching)
* [Joined shapes](#joined-shapes)
* [Physics](#physics)
* [Text over the world](#text-over-the-world)
* [Keys and the mouse](#keys-and-the-mouse)
* [Frames and timers](#frames-and-timers)
* [How it's drawn](#how-its-drawn)
* [Testing a world without a person](#testing-a-world-without-a-person)
* [Not in world yet](#not-in-world-yet)

## A world

<!-- gui: frames 60; pixel 160 220; close -->
```cabby
use world

object spinner : world.window {
	world.shape Cube

	void build {
		set_title "Spinner"
		set_size 320, 240
		add_plane 20, 20, "forestgreen", 0, 0, 0
		Cube = add_box 1, 1, 1, "orange", 0, 0.5, 0
		point_camera_at 0, 0.5, 0
		on_frame step
	}

	void step {
		Cube.turn 1          // a degree a frame
	}
}

int main {
	spinner S
	S.run
	println "turned", S.Cube.angle, "degrees"
}
```

```text
pixel 160 220: #239024
turned 60.0 degrees
```

## Where things are

Distances are in **metres**, as a person would think of them, and **y is
up**. The ground is usually a plane at y 0. A shape's position is its
**middle**: a box a metre high stands on the ground at y 0.5, and a ball
of radius 0.3 rests on it at y 0.3.

The camera starts where a person might stand, at 0, 1.6, 6, looking
along **-z** (into the screen). For a shape too, -z is forward: at angle
0 it faces -z, and `move_forward` moves it that way. Angles are in
**degrees**: `turn` turns a shape round, to its left (counterclockwise,
seen from above), as a person turns.

## world.window

| Member | What it does |
|---|---|
| `void build` | Override it: add the shapes, lamps and handlers here. |
| `void run` | Shows the window and runs the world, until it's closed. |
| `void close` | Closes the window, ending `run`. |
| `void set_title const str &Title` | The window's title. |
| `void set_size int Width, int Height` | The window's size to begin with, in pixels (800 by 600). Made bigger, more of the world is seen. |
| `int width`, `int height` | The window's size now, in pixels: what it was made, or what it's been made since (dragged, or filling the screen, as a tiling window manager such as Sway makes it). |
| `void set_background const str &Color` | The sky: `"skyblue"` to begin with. |
| `void set_gravity double G`, `double gravity` | How fast things fall: see [Physics](#physics). |
| `void show_message const str &Text` | Shows a message, with an OK button. |
| `void ask_save_file const str &Suggested, const str &Kind, const str &Ending`, `void ask_open_file const str &Where, const str &Kind, const str &Ending` | The desktop's own file dialog: where to save (`"untitled.glb", "3D models", "glb"`), or a file to open. The program goes on while it's open (`asking_file`); in the frame after it's answered, `file_answered` is true, and `chosen_file` is the full path chosen, or `""` if it was cancelled. Under a script, `pick PATH` or `cancel` answers it. |
| `void add_shortcut const str &Keys, handler h` | Calls `h` for these keys: `"P"`, `"F5"`, `"Ctrl+S"`. |
| `world.shape add_box double Width, double Height, double Depth, const str &Color, double X, double Y, double Z` | A box, Width across (x), Height high (y), Depth deep (z), its middle at X, Y, Z. |
| `world.shape add_ball double Radius, const str &Color, double X, double Y, double Z` | A ball. |
| `world.shape add_plane double Width, double Depth, const str &Color, double X, double Y, double Z` | Flat, facing up: the ground, a floor. Seen from below too. |
| `world.shape add_cylinder double Radius, double Height, const str &Color, double X, double Y, double Z` | A cylinder, standing up. |
| `world.shape add_cone double Radius, double Height, const str &Color, double X, double Y, double Z` | A cone, its point up. |
| `world.shape add_wedge double Width, double Height, double Depth, const str &Color, double X, double Y, double Z` | A box cut corner to corner: its bottom whole, a sheer face at its front (-z, the way shapes face), and a slope up to it from the back's bottom edge. A ramp, a roof's side, a ledge. Turn it (`set_angle`) to face another way. |
| `world.shape add_model const str &Path, double X, double Y, double Z` | A model made in Blender: see [Models from Blender](#models-from-blender). |
| `world.shape add_mesh const list double &Points, const list int &Triangles, const str &Color, double X, double Y, double Z` | A shape of your own, of triangles: see [Shapes of your own](#shapes-of-your-own). |
| `world.shape add_line double X1, double Y1, double Z1, double X2, double Y2, double Z2, double Thick, const str &Color` | A line from one place to another: a box Thick across, as long as it takes. `Line.lay X1, Y1, Z1, X2, Y2, Z2` moves it. |
| `double screen_x double X, double Y, double Z`, `double screen_y ...` | Where a place in the world is in the window, in pixels from its top left, as the mouse's place is (`-1` for both when it's behind the camera): to find what's under the mouse, a corner or an edge, by how near it is. |
| `list world.shape shapes_in const str &Group` | The shapes in a group, in the order they were added (`""`: all), even where a shape added later took the place of one removed. |
| `list world.shape touching const world.shape &Shape, const str &Group` | Those in a group (`""`: any) that the shape touches. |
| `world.lamp add_lamp double X, double Y, double Z, const str &Color, double Reach` | A lamp: see [Light](#light). |
| `world.text add_text const str &Text, double X, double Y` | Text over the world: see [Text over the world](#text-over-the-world). |
| `world.panel add_panel double X, double Y, double Width, double Height, const str &Color` | A box over the world: see [Panels](#panels). |
| `world.picture add_picture const str &Path, double X, double Y, double Width, double Height`, `world.picture add_picture_of const bytes &Data, ...` | A picture over the world, from a file or from its bytes: see [Pictures](#pictures). |
| `int random int From, int To` | A whole number from From to To, both included. |

The light, the camera, keys, the mouse, frames and timers are in their own
sections below.

## world.shape

| Member | What it does |
|---|---|
| `double x`, `double y`, `double z` | Where its middle is. |
| `void move_to double X, double Y, double Z` | Puts it there. |
| `void move double Dx, double Dy, double Dz` | Moves it by that much each way. |
| `void move_forward double Distance` | Moves it the way it faces, flat (its height stays as it is). Below 0: backwards. |
| `void move_sideways double Distance` | Moves it to its right (below 0: its left). |
| `double angle`, `void set_angle double Degrees`, `void turn double Degrees` | Which way it faces, round y: 0 to 360, 0 facing -z. `turn` turns it to its left (below 0: its right). |
| `double tilt`, `void set_tilt double Degrees`, `void tilt_by double Degrees` | Its nose up (below 0: down), round its own x. A cylinder tilted 90 lies on its side, a coin on its edge. |
| `double roll`, `void set_roll double Degrees`, `void roll_by double Degrees` | Leaning over sideways. |
| `void set_size double Width, double Height, double Depth` | Its size, in metres. |
| `double scale`, `void set_scale double Scale` | Bigger or smaller, all ways: 2 is twice the size. |
| `void set_color const str &Color` | Its color: `"orange"`, `"#336699"`. With a fourth pair, `"#33669980"`, it's see-through (`80`: half; `ff`: solid): what's behind it shows through, blended, and it hides nothing, as glass, water or a ghost. |
| `void set_shine double Shine`, `double shine` | How much the sun shines off it, a highlight where it's turned to the sun as seen from the camera: 0 (none, to begin with) to 1 (polished, or wet). Water's is 0.8. |
| `void set_picture const str &Picture` | A picture on it (PNG, JPEG, BMP or GIF): on each side of a box, round a ball or cylinder, over a plane. Its color tints the picture: `"white"` for none. Where the picture is see-through, so is the shape. |
| `void set_picture_size double Metres` | The picture repeated, each copy that many metres across: grass on a field, tiles on a floor. 0: once, stretched. |
| `bool visible`, `void set_visible bool On` | Hidden shapes aren't drawn (and can't be clicked). |
| `bool glow`, `void set_glow bool On` | A glowing shape is drawn in its own color whatever the light, with no shading and no shadow: a bulb, a lit window, a beam. It doesn't light what's around it; add a lamp for that. |
| `void remove`, `bool removed` | Takes it out of the world. |
| `void set_group const str &Group`, `str group` | A name for shapes of a kind: `"coins"`, `"walls"`. |
| `bool touches const world.shape &Other` | See [Touching](#touching). |
| `double distance_to const world.shape &Other` | How far its middle is from the other's. |
| `double top`, `double bottom` | The height of its top and bottom: `Lid.move_to 0, Box.top + 0.05, 0`. |
| `bool same_as const world.shape &Other` | True for two names for one shape. |
| `void join const world.shape &Other`, `void unjoin`, `bool joined`, `double world_x`, `world_y`, `world_z` | See [Joined shapes](#joined-shapes). |
| `void set_falls bool On`, `bool falls`, `bool on_ground`, `void set_solid bool On`, `bool solid` | See [Physics](#physics). |
| `void set_velocity double X, double Y, double Z`, `void push double X, double Y, double Z`, `double velocity_x`, `velocity_y`, `velocity_z`, `void set_bounce double Bounce`, `void set_friction double Friction` | See [Physics](#physics). |

A shape is turned round y first, then tilted, then rolled: so `turn` always
turns it as a person turns, however it's tilted.

## Models from Blender

A model made in Blender (or any 3D program that writes glTF 2.0) is
brought in with `add_model`, and is a `world.shape` like any other: it
moves, turns, scales, touches and is clicked on the same way.

```cabby
Robot = add_model "models/robot.glb", 0, 0, 0
Robot.play "Walk"
```

**Exporting it.** In Blender, File > Export > glTF 2.0, as **glTF Binary
(.glb)**: one file, its pictures inside it. (A `.gltf` file, with its
`.bin` and pictures beside it, is read too.) Make the model:

* **facing Blender's front** (towards you in the front view): it then
  faces -z, as every shape does, and `move_forward` walks it forwards;
* **its feet at the origin**: X, Y, Z in `add_model` is where Blender's
  origin goes, so a character put at y 0 stands on the ground;
* **a metre being a metre** (Blender's units are metres already).

What comes with it:

* **Its meshes**, each as it hangs from its object in Blender, moved,
  turned and sized as there.
* **Its materials' colors** (Base Color), as Blender shows them (glTF
  keeps colors linear, as light adds up; Cabby turns them into the
  colors a screen shows, sRGB, as `"#e8762c"` is), and their
  **pictures** (an Image Texture into Base Color). A model from
  Sketchfab or an older exporter may give them the older way
  (KHR_materials_pbrSpecularGlossiness: a "diffuse" color and picture),
  which is read as Base Color. A picture set to Closest in Blender stays
  sharp, as pixel art should. Where a picture is see-through, so is the
  model. `set_color` tints the whole model (`"white"`: as made), and
  `set_picture` puts a picture of your own on all of it.
* **Its armature**: a character's mesh bends with its bones.
* **Its animations**: each of Blender's actions, by its name.

A model is the size it was made: `set_scale` makes it bigger or smaller
(`set_size` is for the built-in shapes). Its box, for `top` and `bottom`,
is the box round it as made.

**A model is solid where its triangles are.** One that doesn't fall (a
street, a room, a hill, an arch) is, for what falls onto it or runs into
it, for `touches`, rays and the mouse, its own triangles (as they are at
rest), not a box round it: two houses made in one file, with a street
between them, let a hero walk down the street; a hero walks up a hill
made in Blender, and under an arch. One that falls (a hero) is the box
round all of it, as it moves (and one that tumbles, the box round it as
made, turning with it).

| Member | What it does |
|---|---|
| `void play const str &Name` | Plays an animation over and over: `Hero.play "Walk"`. Playing it already, it goes on, so it can be said every frame a key is held. |
| `void play_once const str &Name` | Plays one once, to its end, where it stays: `"Jump"`, `"Wave"`. |
| `void stop_animation` | Back to how it was made. |
| `void set_animation_speed double Speed` | 1 as made, 2 twice as fast, 0.5 slower, -1 backwards. |
| `str playing` | What it's playing now (`""`: nothing, or a `play_once` has ended). |
| `double animation_time` | How far through it, in seconds. |
| `list str animations` | The animations it has, by name. |

An animation runs with the frames, so it waits while the world is paused,
and under a test script it's the same every time.

Not yet: shape keys (morph targets), cameras and lights made in Blender,
and Blender's own materials beyond their color and picture (shininess,
bumps).

**Squeezed small, or with other pictures.** A model made with Draco or
meshopt compression, or whose pictures are KTX2 or WebP, can't be read:
`add_model` stops and says which, and how to make it again (in Blender,
export with compression off and pictures as PNG or JPEG). A picture that
isn't needed to read the model, but can't be read itself, is said once,
and the model shows its colors instead. Models from AI model makers are
often like this, and often very detailed (a few thousand triangles is
plenty for a character), centred on their middle rather than standing on
their feet, and sized at random: Blender puts all of that right, and
Apply > All Transforms keeps it.

**Without Blender.** `tools/prepare-model.py`, in Cabby's source, makes
a `.glb` from Sketchfab ready for a game: `--scale`, or `--height` (so
many metres tall, its feet at 0), `--center` (its middle where it's
put), `--turn` (to face forwards, -z), `--lift`, `--forward` (back, given less than 0: a long
animal's middle where it's put), `--rename OLD=NEW` and `--keep NAME` for
its animations, and `--still idle=walk` (a model with only a walk can
stand still with its first moment), and `--color MATERIAL=#rrggbb`
(one of its materials made a color: a baker's clothes white), and
`--pictures 512` (its pictures no bigger than that: a smaller file; it
needs Pillow, `pip install pillow`), and `--only NAME` (only one part of
it, where it stands: one tree from a pack of them; the parts are listed
when it's given only the model). It also
makes every animation move
every bone that any of them moves, so one played after another never
leaves a leg where the last put it, and keeps only what's used, so the
file is no bigger than it needs to be. Given only the model, it says
what's in it: its triangles, its size in metres, its animations and
materials, and who made it.

## Light

Every shape is lit by three kinds of light, added together:

* **The sun**: light from far away, all one way. It starts coming down
  from behind the camera's left. `set_sun X, Y, Z` gives the way it shines
  (`0, -1, 0` is straight down, at noon); `set_sun_color` its color
  (`"white"` is bright; `"black"` turns it off, for night).
* **The light all round** (ambient), which reaches even the shade:
  `set_ambient "#59596a"` to begin with. Brighter, nothing is dark;
  `"black"`, the shade is black.
* **Lamps**: light from a place, falling off with distance until it
  reaches no further. `add_lamp X, Y, Z, Color, Reach` adds one; a
  `world.lamp` has `x`, `y`, `z`, `move_to`, `set_color`, `set_reach` and
  `remove`. A lamp carried by the walker is moved with it each frame. The
  eight nearest the camera are lit, if there are more.

**Shadows.** The sun casts them: what's in its way shades what's behind
it, from the ground under a ball to a wall's shadow across a path, and
where a picture is see-through (leaves), its shadow is too. A shape
that's see-through all over (glass, water, a fluid: its color with a
fourth pair below `ff`) lets the sun through and casts none. They're cast
in the 30 metres round the camera, ahead of it, and move with it.
Lamps cast none.

| Member | What it does |
|---|---|
| `void set_shadows bool On`, `bool shadows` | Shadows, on to begin with: `set_shadows false` for none. |
| `void set_shadow_reach double Metres` | How far round the camera they're cast: 30 to begin with, from 1 to 500. Further, a larger world is shadowed, and its shadows' edges are a little blurrier. |

With the sun out (`set_sun_color "black"`) or shining up, there are none.

A ball a metre and a half up, the sun shining a little sideways: its
shadow falls on the ground a metre and a half to its right.

<!-- gui: frames 1; pixel 133 100; pixel 60 100; close -->
```cabby
use world

object noon : world.window {
	void build {
		set_size 200, 200
		add_plane 20, 20, "gray", 0, 0, 0
		add_ball 0.5, "orange", 0, 1.5, 0
		set_sun 1, -1, 0             // shining to the right, and down
		move_camera_to 0, 8, 0.001   // looking straight down
		point_camera_at 0, 0, 0
	}
}

int main {
	noon N
	N.run
}
```

```text
pixel 133 100: #2d2d33
pixel 60 100: #7a7a7c
```

## The camera

| Member | What it does |
|---|---|
| `void move_camera_to double X, double Y, double Z` | Puts it there. |
| `void move_camera double Dx, double Dy, double Dz` | Moves it by that much. |
| `void camera_forward double Distance` | Forward the way it looks, flat, as a person walks. |
| `void camera_sideways double Distance` | To its right (below 0: left). |
| `void point_camera_at double X, double Y, double Z` | Turns it to look at that place. |
| `void turn_camera double Left, double Up` | Turns it, in degrees: left (below 0: right), and up (below 0: down). |
| `void set_camera_angle double Angle, double Tilt` | Which way it looks: its angle round, as a shape's, and up or down (from -89 to 89). |
| `double camera_x`, `camera_y`, `camera_z`, `camera_angle`, `camera_tilt` | Where it is, and which way it looks. |
| `void set_field_of_view double Degrees` | How much it sees, top to bottom: 60 to begin with. Less is zoomed in. |
| `void set_orthographic double Height`, `double orthographic` | No perspective: what's further away is no smaller, and lines side by side stay side by side, as in a plan or a technical drawing. `Height` is how many metres it sees, top to bottom; 0 is perspective again, as it begins. `screen_x`, `screen_y` and `shape_at_mouse` follow it. |
| `void follow const world.shape &Shape, double Distance, double Height` | Keeps it Distance metres behind the shape and Height above it, looking at it, as it moves and turns: the camera of most 3D games. Moving or pointing the camera stops it. |

A first-person game moves the camera itself, as the player's eyes:

<!-- check -->
```cabby
use world

object walk : world.window {
	void build {
		add_plane 40, 40, "forestgreen", 0, 0, 0
		add_box 2, 3, 2, "brown", 0, 1.5, -6
		lock_mouse true
		on_frame step
	}

	void step {
		turn_camera -mouse_moved_x * 0.2, -mouse_moved_y * 0.2
		if key_hold "w" {
			camera_forward 0.08
		}
		if key_hold "s" {
			camera_forward -0.08
		}
		if key_hold "a" {
			camera_sideways -0.08
		}
		if key_hold "d" {
			camera_sideways 0.08
		}
	}
}

int main {
	walk W
	W.run
}
```

## Touching

`A.touches B` is true when the two overlap: the boxes round them do, as
they stand (turned, the box round a shape grows to hold it); and for a
shape that's solid where its triangles are (see
[Physics](#physics): a wedge, a turned box, a model that doesn't fall), the
other's box and its triangles. It's quick, and right for boxes standing
straight; for balls it's true a little early, at the corners of their
boxes. A plane is touched by anything resting on it. `touching Shape,
"coins"` gives every coin the shape touches.

## Joined shapes

A shape joined to another moves and turns with it: a car's wheels, a hat
on a head, a lamp's shade. `Wheel.join Car` joins it where it is; from
then on its `x`, `y`, `z` and angles are counted from the car (along the
car's own directions), so `Car.turn 90` carries the wheel round with it,
and `Wheel.roll_by 10` still spins it on the car. `world_x`, `world_y` and
`world_z` say where it is in the world, joined or not.

| Member | What it does |
|---|---|
| `void join const world.shape &Other` | Joined to Other, staying where it is. A shape is joined to one other at a time (joining again moves it), and not to itself or to one joined to it. |
| `void unjoin`, `bool joined` | On its own again, where it is. |
| `double world_x`, `world_y`, `world_z` | Where its middle is in the world. |

Hiding or removing a shape hides or removes what's joined to it. A
joined shape doesn't fall by itself: what it's joined to does, and it
lands with it (a car on its wheels).

## Shapes of your own

`add_mesh` makes a shape of triangles you give it: its **points**, x, y
and z of each in turn, counted from where the shape is; and its
**triangles**, three of the points each, counted from 0. A triangle faces
the side its points go round counterclockwise; it's flat (one way all
over), and seen from both sides. `set_mesh` gives the shape new points
and triangles, as it's shown: a program that changes a model, a corner
at a time, says what it is now. They go to C all at once, not a point at
a time, so a mesh of a million triangles is quick to make, interpreted
too.

| Member | What it does |
|---|---|
| `void set_mesh const list double &Points, const list int &Triangles` | Its points and triangles, given again. |

A mesh shape is moved, turned and scaled as any shape is (`set_scale`,
not `set_size`: it's the size its points make it), and its box, for
`top`, `bottom` and `touches`, is the box round its points.

A triangle, and then a square, two triangles, in its place:

<!-- gui: frames 2; pixel 100 100; tap space; frames 1; pixel 60 80; close -->
```cabby
use world

object shapes : world.window {
	world.shape Mine

	void build {
		set_size 200, 200
		list double Points = {-1, 0, 0, 1, 0, 0, 0, 1.5, 0}
		list int Triangles = {0, 1, 2}
		Mine = add_mesh Points, Triangles, "orange", 0, 0, 0
		move_camera_to 0, 0.5, 4
		point_camera_at 0, 0.5, 0
		on_frame step
	}

	void step {
		if key_press "space" {
			list double Square = {-1, 0, 0, 1, 0, 0, 1, 1, 0, -1, 1, 0}
			list int Halves = {0, 1, 2, 0, 2, 3}
			Mine.set_mesh Square, Halves
		}
	}
}

int main {
	shapes S
	S.run
}
```

```text
pixel 100 100: #c37e00
pixel 60 80: #c37e00
```

## Physics

A shape that **falls** is pulled down by gravity, lands on what's solid,
bounces, and is stopped by what it runs into, all by itself, each frame
after `on_frame`'s handler:

```cabby
Ball.set_falls true
```

Everything is **solid** to begin with: the ground, walls, other shapes.
`set_solid false` lets falling things through (a coin to be picked up, a
ghost), and `touches` still sees them.

| Member | What it does |
|---|---|
| `void set_falls bool On`, `bool falls` | Falling, landing and bouncing, or not (to begin with). |
| `bool on_ground` | Standing on something: for jumping only when it can (`if Hero.on_ground { Hero.push 0, 5, 0 }`). |
| `void set_velocity double X, double Y, double Z` | How fast it's going each way, in metres a second. |
| `void push double X, double Y, double Z` | As much again, added: a jump, a kick. |
| `double velocity_x`, `velocity_y`, `velocity_z` | How fast it's going now. |
| `void set_bounce double Bounce` | How much of its speed it keeps bouncing back: 0, none (a sack); 1, all (a superball); 0.3 to begin with. Slower than a metre a second, it doesn't bounce, and comes to rest. |
| `void set_friction double Friction` | How quickly it slows on the ground: 0 is ice, 0.5 to begin with. A ball rolls on, a tenth as slowed. |
| `void set_solid bool On`, `bool solid` | Whether falling things land on it and are stopped by it (true to begin with). |
| `void set_gravity double G`, `double gravity` | The world's (world.window's): 9.8 metres a second, each second, the Earth's, to begin with. The Moon's is 1.6; 0, nothing falls. |

A shape with a velocity that **doesn't** fall just moves by it, each
frame, through whatever's there: a platform, a lift, a door. What stands
on it rides along.

Moving a falling shape by hand (`move_forward`, `move_to`) works as
before, and what's solid still stops it: a hero who falls is walked with
`move_forward` and can't walk through walls. Two falling shapes push
each other apart, and stack.

What falls is a ball, if it's a ball, or the box round it, as it stands
(see [Touching](#touching)). What it lands on and runs into is:

* a plane, or a box standing straight: itself;
* anything else that doesn't fall (a wedge, a cylinder, a cone, a box
  turned, a mesh shape, a model): **its own triangles**. A wedge is a
  ramp, a cylinder on its side is round on top, a hill made in Blender is
  a hill. The triangles are kept in a tree of boxes, made again only when
  the shape moves, so a model of thousands costs little.

**Slopes.** Standing on a slope, a shape stays put if its friction is at
least the slope's steepness (0.5, to begin with: up to about 27 degrees),
and walks up and down it; on a steeper one, or with less friction (ice,
0), it slides down. A ball rolls down any slope.

**Steps.** `Hero.set_climb 0.3` lets a hero, standing, walk up onto
anything no higher than 30 centimetres that it runs into: stairs, a kerb.
Only standing: in the air, off a box's edge, it can't step back onto it.

**A capsule hero.** `Hero.set_capsule 0.3` makes a falling shape a
capsule (a cylinder with round ends, upright), 30 centimetres in radius,
as tall as it is, instead of its box, as a hero is in most games: it
slides along walls and round corners instead of catching on them, rides
up a kerb lower than its radius without `set_climb`, and stands on a
slope at one point. It's met as a column of balls, half a radius apart.

A hero (a shape with `set_capsule` or `set_climb`) is moved by its script
each frame, pressing into what's in its way. So it isn't lifted by what's
steeper than ground: running into a crate's tilted face, or a box's edge
in the air, it's stopped, not sent up it; and a crate rolling into it
pushes it aside, not up on top of it.

**Rays.** `ray_hit X, Y, Z, DX, DY, DZ, Far` (the window's) gives the first
solid shape along a ray, as a `world.hit`: whether it met one (`Hit`),
which (`Shape`), how far (`Distance`), where (`X`, `Y`, `Z`), and the way
the face it met looks (`Nx`, `Ny`, `Nz`). A ray doesn't meet a shape it
starts inside, so a ray from the hero's middle, down, finds the ground
under its feet:

```cabby
world.hit Under = ray_hit Hero.x, Hero.y, Hero.z, 0, -1, 0, 0
if Under.Hit && Under.Distance < 0.6 && Under.Ny > 0.7 {
	println "nearly down, on ground that's flat enough"
}
```

| Member | What it does |
|---|---|
| `void set_climb double Height`, `double climb` | A step this high or lower, run into while standing, it goes up onto (0, none, to begin with). |
| `void set_capsule double Radius`, `double capsule` | Falling, a capsule this wide, as tall as it is (0, its box, to begin with). |
| `world.hit ray_hit double X, double Y, double Z, double DX, double DY, double DZ, double Far` | The window's: the first solid shape along a ray, no further than `Far` (0: as far as there is). |

### Tumbling

A shape that **tumbles** falls, and turns as it falls, as a real crate or
ball does: pushed off a ledge, it tips over the edge, lands on a corner
and rolls onto a face; a ball rolls down a ramp, spinning; a stack of
crates stands, and falls when one's knocked out; a barrel on its side
rolls, and stood on its end, stands. It's a rigid body: a ball, a
cylinder, or the box round its shape as made, with a mass, a velocity
and a spin. Each frame, in two steps, it meets what it touches at points
(its corners, or a cylinder's points round its two rims, in what's solid,
and what's solid's corners in it, along the way they're least far into
each other),
and is pushed apart from it there, ten times over, each push changing
how it moves and spins (as Erin Catto's Box2D does), and slowed there by
its friction. One that's hardly moved for half a second, touching
something, rests until something hits it, and costs next to nothing
while it does. Only those whose boxes overlap are tried against each
other (found left to right), so a few hundred crates are quick: two
hundred, settled, take under a millisecond a frame; four hundred,
tumbling, about six.

A hero (falling, not tumbling) meets a shape that tumbles as it does one
that doesn't move, its triangles, and pushes it as it goes, by their
masses; standing, it holds up what lands on it.

```cabby
Crate = add_box 1, 1, 1, "orange", 0, 3, 0
Crate.set_tumbles true                  // it falls, too
Crate.set_velocity 2, 0, 0
```

| Member | What it does |
|---|---|
| `void set_tumbles bool On`, `bool tumbles` | Turning as it falls, a rigid body (it falls too). |
| `void set_mass double Kilograms`, `double mass` | How heavy it is: what pushes what, and what floats. Its size times its density, unless it's given. |
| `void set_density double Density` | Kilograms a cubic metre: 500 (wood) to begin with; water's is 1000, stone's about 2500. |
| `void set_spin double X, double Y, double Z`, `double spin_x`, `spin_y`, `spin_z` | How fast it turns, tumbling: radians a second round x, y and z. |

### Joints

A shape that tumbles can be held to another, or to the world: by a
**pin** at a point (free to turn any way: a chain's links), a **hinge**
(turning only round a line: a door, a wheel, a lid), or a **rope** (no
further than it was, from a point on it to a point on the other: a
lantern hanging, a bucket). The other may tumble too, or not; then it
holds its end still, as the world does (`world.shape{}` is the world
itself). Each is pushed, as a contact is, ten times a step, until its
points meet and its lines are one. What's joined doesn't meet what it's
joined to.

```cabby
world.joint Hinge = Door.hinge Post, 0.1, 1, 0, 0, 1, 0    // at the post, round up
Hinge.set_limits -100, 100                                  // it opens no further
for I in 4 {
	world.shape Wheel = add_cylinder 0.3, 0.2, "black", WheelX[I], 0.3, WheelZ[I]
	Wheel.set_tilt 90                                       // on its side
	Wheel.set_tumbles true
	world.joint Axle = Wheel.hinge Car, WheelX[I], 0.3, WheelZ[I], 0, 0, 1
	Axle.set_motor -6, 40                                   // driven: a car
}
Lantern.rope Beam, 6, 2.7, 0, 5, 2.9, 0
```

| Member | What it does |
|---|---|
| `world.joint pin const world.shape &To, double X, double Y, double Z` | A shape's: held to `To` at a point (in the world, now). |
| `world.joint hinge const world.shape &To, double X, double Y, double Z, double AX, double AY, double AZ` | Held at a point, turning only round the line that goes the way `AX, AY, AZ`. |
| `world.joint rope const world.shape &To, double X, double Y, double Z, double TX, double TY, double TZ` | Tied from a point on it to one on `To`, as long as it is now. |
| `void set_motor double Speed, double Strength` | A hinge's: turning at `Speed` (radians a second) no harder than `Strength` (newton metres; 0, off). |
| `void set_limits double Low, double High`, `double angle` | A hinge turns no further than these (degrees from where it was made); how far it has. |
| `void set_length double Metres`, `void remove` | A rope's length; and the joint gone. |

### Cloth

`add_cloth Width, Height, Color, X, Y, Z` is a cloth, upright (facing z),
and `add_cloth_flat` one lying flat: a grid of points ten centimetres
apart, each held to those beside it, across from it and two along (as
Thomas Jakobsen's cloth in Hitman was), so it hangs, keeps its shape and
folds. It falls, blows in the wind, and drapes over what's solid. Pinned,
a point stays where it is (a curtain on its rail), or goes where a shape
carries it (a cape on a hero, a flag on a pole that moves). Each point is
tethered to the pins, never further from them than it is across the
cloth, so a cape caught on a post as its hero runs on is pulled free,
not stretched.

```cabby
Flag = add_cloth 1.6, 1, "red", -3.15, 3.4, 0
Flag.pin -3.95, 3.9, 0                  // at the pole, top and bottom
Flag.pin -3.95, 2.9, 0
Flag.set_wind 6, 0, 1
Cape = add_cloth 0.6, 1, "purple", Hero.x, Hero.y + 0.2, Hero.z + 0.25
Cape.pin_top_to Hero
```

| Member | What it does |
|---|---|
| `world.cloth add_cloth double Width, double Height, const str &Color, double X, double Y, double Z`, `add_cloth_flat` | The window's: a cloth, upright, or lying flat (`Height` its depth). |
| `void pin double X, double Y, double Z`, `void pin_to const world.shape &Shape, double X, double Y, double Z` | The point nearest a place held there, or carried by a shape. |
| `void pin_top`, `void pin_top_to const world.shape &Shape`, `void unpin` | Its top edge (a flat one's back edge) held, or carried; nothing held. |
| `void set_wind double X, double Y, double Z` | The wind on it, metres a second. |
| `void set_stiffness double Stiffness` | How little it stretches: up to 1 (0.9 to begin with). |
| `int count`, `double point_x int I`, `point_y`, `point_z` | Its points, row by row from the top, and where each is. |
| `void set_color const str &Color`, `void remove` | Its color; and gone. |

### Shattering

`Window.set_breaks 3` makes a shape shatter when it's hit at least 3
metres a second, by what falls or tumbles into it, or it into something
(a vase dropped): it's gone (hidden, no longer solid: `broken` is true),
and in its place are pieces of it, each tumbling, sent on outward from
the blow and spinning. They're shards, to begin with: its box cut again
and again at random, a pane's first cuts through where it was hit, so it
cracks out from there as glass does, a different way wherever it's hit.
Each shard meets what's around it as the box round it. Or, with
`set_shards false`, blocks: its box cut straight, at uneven places each
way. What hit it goes on through, as if it weren't there. The pieces are
in its group, and don't break again. `shatter` breaks it now.

| Member | What it does |
|---|---|
| `void set_breaks double Speed` | It shatters when hit this hard (metres a second; 0, never, to begin with). |
| `bool broken`, `void shatter` | It has; and broken now. |
| `void set_shards bool On`, `bool shards` | Shards, cut at random (true, to begin with), or blocks, cut straight (false). |

### Water

`add_pool Width, Height, Depth, Color, X, Y, Z` is a box of water, lined
up with the world, its top in waves: see-through (`""` gives water's own
color, `"#2f7fd8a0"`; give one that's see-through, with its fourth pair of
digits). Nothing's stopped by it. What falls into it is held up by the
water it puts aside (as Archimedes found): a shape lighter than water
(its density under 1000) floats, as much of it under as it's dense (a
crate of wood, half under); one heavier sinks; and all of it is slowed as
it moves through the water. A shape that tumbles is held up at 27 points
through it, each pushing up where it's under, so it rights itself, rolls
onto its broad side, and rocks with the waves.

Its top ripples, too: a grid of points 25 centimetres apart, each pulled
toward those beside it (the wave equation), so what falls in pushes it
down and rings spread out from it, come back off its sides and calm; what
moves through it leaves a wake, and drops of a fluid falling in splash
it. What floats rides the ripples. The sun shines off it (its `shine`,
0.8), so they glint. Its sides and bottom are drawn a centimetre in, so
a pond's walls and floor, just where its edges are, don't flicker with
them.

| Member | What it does |
|---|---|
| `world.shape add_pool double Width, double Height, double Depth, const str &Color, double X, double Y, double Z` | The window's: water, its top at `Y + Height / 2`. |
| `void set_waves double Height` | Water's: how high its waves are, in metres (0.04 to begin with; 0, still). |
| `void set_current double VX, double VZ`, `double current_x`, `current_z` | Water's: its current, in metres a second (none to begin with): what floats in it is carried along, a hero in it as it wades, and its waves move with it. A stream to a waterfall, a river. |
| `double top_at double X, double Z` | Water's: how high its top is there now, its waves and ripples (a boat's bob). |
| `bool in_water`, `double under_water` | A falling shape's: some of it under water, and how much (0 to 1): to swim, or for a boat. |

### Fluids

`add_fluid Width, Height, Depth, Color, X, Y, Z` is water in drops (each 5
centimetres across, to begin with: `set_drop_size` for bigger or smaller):
a block of them, that falls, flows, splashes
and fills what holds it, and `pour` adds more, from a tap. They're kept as
dense as water, each step (Macklin and Müller's position-based fluids:
each drop moved, three times over, until those near it are as close as
water's); they meet what's solid as balls do, never going through a thin
wall, and push what falls or tumbles as they hit it. Something that
comes in among them (a hero jumping in) pushes them aside, a little
faster each step, never shooting them out. A drop that falls into water
(`add_pool`) joins it, so a waterfall poured over a stream's edge into a
pond never fills it up.

Its drops **cling**, as water's do (`set_stickiness`, 0.3 to begin with):
each is drawn toward those a little way off and pushed from those very
near (cohesion, as Akinci, Akinci and Teschner have it), so drops gather
into beads and a body of it holds together at its top; and a drop within
half its size of something solid is drawn onto it and held from sliding
along it, moving as it moves, so a finger dipped in water comes out with
a drop on it, and drops run slowly down the side of a glass. Drops meet
what moves first and what doesn't last, so nothing pushes one through a
floor.

Drawn, it's one **smooth surface** round its drops, as water looks: each
drop a ball of "density" fading out to twice its size, summed on a grid
round the fluid, the surface where the sum is 0.6 (metaballs, found by
cutting each cube of the grid in six tetrahedra), its normals the way
the sum falls away, and the sun's shine on it. A drop with hardly any
near it (spray, a drip) is a round bead of its own. `set_smooth false`
draws a small ball for each drop instead. A few thousand drops are quick
(two and a half thousand, about 10 milliseconds a frame, the surface 2 of
them); twenty thousand is the most a fluid has.

<!-- gui: frames 400 -->
```cabby
use world

object filling : world.window {
	world.fluid Water

	void build {
		add_plane 20, 20, "forestgreen", 0, 0, 0
		add_box 1, 0.05, 1, "white", 0, 0.025, 0     // a glass: its floor and walls
		add_box 0.05, 1.2, 1, "#ddeeffa0", -0.525, 0.6, 0
		add_box 0.05, 1.2, 1, "#ddeeffa0", 0.525, 0.6, 0
		add_box 1.1, 1.2, 0.05, "#ddeeffa0", 0, 0.6, -0.525
		add_box 1.1, 1.2, 0.05, "#ddeeffa0", 0, 0.6, 0.525
		Water = add_fluid 0.4, 0.4, 0.4, "", 0, 1.7, 0
		on_frame step
	}

	void step {
		if frame < 240 && frame % 2 == 0 {
			Water.pour -0.2, 1.8, 0, 0.3, -1, 0, 14   // a tap
		}
		if frame == 360 {
			close
		}
	}
}

int main {
	filling F
	F.run
	println F.Water.count_in(-0.5, 0, -0.5, 0.5, 1.2, 0.5), "of", F.Water.count, "drops in the glass"
}
```

```text
1157 of 1157 drops in the glass
```

| Member | What it does |
|---|---|
| `world.fluid add_fluid double Width, double Height, double Depth, const str &Color, double X, double Y, double Z` | The window's: a block of drops. |
| `int pour double X, double Y, double Z, double VX, double VY, double VZ, int N` | Up to `N` more drops from a tap at `X, Y, Z`, moving at `VX, VY, VZ` (none where a drop already is, or inside something solid: how many came). |
| `int count`, `int count_in double X0, double Y0, double Z0, double X1, double Y1, double Z1` | How many drops there are, and how many are in a box (how full a glass is). |
| `double drop_x int I`, `drop_y`, `drop_z` | Where drop `I` is. |
| `void set_viscosity double Viscosity` | How thick it is: 0 runs freely, 0.05 (water) to begin with, 0.6 honey. |
| `void set_drop_size double Metres`, `double drop_size` | How far apart its drops are (0.05 to begin with; 0.02 to 0.5): smaller, finer, but more of them for as much fluid, and slower. |
| `void set_stickiness double Stickiness`, `double stickiness` | How much its drops cling, to each other and to what they touch: 0 (not at all) to 1; 0.3, water, to begin with. |
| `void set_smooth bool On`, `bool smooth` | Drawn as one smooth surface (true, to begin with), or a small ball for each drop. |

**Melting, and soaking up.** A shape with `set_melts true` melts when
something that moves (falls or tumbles) touches it: a hero walking into a
ball of ice, a block of jelly dropped on a crate. It's gone, and in its
place is a fluid, as much as it was (its ball, its cylinder or its box,
in drops: a big one in bigger drops, about fifteen hundred at most, so
it's quick), its color, going as it went: `melted_into` is that fluid.
`melt` melts it now. A shape with `set_soaks 0.5` soaks up fluid on it
(ground that drinks it): each drop touching it is gone, now and then,
about half the times over a second.

| Member | What it does |
|---|---|
| `void set_melts bool On`, `bool melts`, `bool melted` | It melts, touched by what moves (false, to begin with); and it has. |
| `world.fluid melt`, `world.fluid melted_into` | Melted now, the fluid it's become; and the fluid it melted into. |
| `void set_soaks double Rate`, `double soaks` | Fluid on it soaked up, about `Rate` times over a second (0, none, to begin with). |
| `void set_color const str &Color`, `void remove` | Its color; and gone. |

A ball dropped from four metres, bouncing lower each time until it rests
on the ground:

<!-- gui: frames 400 -->
```cabby
use world

object bouncing : world.window {
	world.shape Ball
	int Landings
	bool WasDown

	void build {
		add_plane 20, 20, "forestgreen", 0, 0, 0
		Ball = add_ball 0.5, "orange", 0, 4, 0
		Ball.set_falls true
		Ball.set_bounce 0.7
		on_frame step
	}

	void step {
		if Ball.on_ground && !WasDown {
			Landings++
		}
		WasDown = Ball.on_ground
		if frame == 300 {
			close
		}
	}
}

int main {
	bouncing B
	B.run
	println "landed", B.Landings, "times, and rests at", B.Ball.y
}
```

```text
landed 7 times, and rests at 0.5
```

## Text over the world

`add_text "Score: 0", 10, 10` writes text in front of everything, its top
left corner 10, 10 pixels from the window's, staying there as the camera
moves: a score, a message, what's being aimed at. A `world.text` has:

| Member | What it does |
|---|---|
| `void set_text const str &Text`, `str text` | What it says. A `"\n"` in it starts a new line. |
| `void move_to double X, double Y` | Where it is, in pixels. |
| `void set_color const str &Color` | `"white"` to begin with. |
| `void set_size double Size` | Its height, in pixels: 20 to begin with. |
| `void set_visible bool On`, `void remove` | Hides it, or takes it away. |
| `double width`, `double height` | How wide it is (its widest line) and how high (all its lines), in pixels, as it's written: to put a panel round it. |

It's written in the desktop's bold sans-serif font (as gui finds fonts),
or with none, Cabby's own.

## Panels

`add_panel 10, 10, 200, 40, "#202024e0"` puts a box over the world, its
top left corner 10, 10 pixels from the window's, 200 across and 40 high: a
toolbar, a button, the box behind a hint. Panels and texts are drawn in the
order they were added, so what's added later is in front: add a panel,
then the text that goes on it. A `world.panel` has:

| Member | What it does |
|---|---|
| `void move_to double X, double Y`, `void set_size double Width, double Height` | Where it is, and how big, in pixels. |
| `void set_color const str &Color` | Its color: `"#rrggbbaa"` is see-through (`aa` from `00`, not at all, to `ff`, solid). |
| `void set_round double Pixels` | Its corners rounded, that many pixels (0, square, to begin with). |
| `void set_visible bool On`, `void remove` | Hides it, or takes it away. |

```cabby
world.panel Box = add_panel 10, 10, 120, 32, "#303036"
Box.set_round 6
world.text Label = add_text "Save", 20, 16
if mouse_x >= 10 && mouse_x < 130 && mouse_y >= 10 && mouse_y < 42 {
	Box.set_color "#4a4a52"         // the mouse is on it
}
```

## Pictures

`add_picture "logo.png", 10, 10, 64, 64` puts a picture over the world,
as a panel is put: its top left corner 10, 10 pixels from the window's,
drawn 64 by 64 (0, 0 for its own size). It's drawn smoothly at any size,
so an icon made bigger than it's shown stays sharp on a screen with
more pixels. `add_picture_of` takes the picture file's bytes instead, so
a program can carry its pictures in itself, needing no file beside it:

```cabby
const str DOT = "iVBORw0KGgoAAAANSUhEUgAAAAQAAAAECAYAAACp8Z5+AAAAG0lEQVR4XmP8z8Dwn4GBgYERQjEwgUkkQFgAALzTAwYSvdUbAAAAAElFTkSuQmCC"
world.picture Icon = add_picture_of bytes.from_base64(DOT), 10, 10, 20, 20
```

A `world.picture` has `move_to`, `set_size`, `set_visible` and `remove`, as
a panel has; and `set_color`, which tints it (`"white"`, as it is, to
begin with; `"#ffffff80"` is it half see-through).

## Keys and the mouse

Keys are read in frames, as in a game, by name (`"up"`, `"space"`, `"w"`,
`"enter"`, `"f1"`, `"keypad 7"` (the number pad's); and `"shift"`,
`"ctrl"` and `"alt"`, either of each, to run while Shift is held, say):

| Member | What it does |
|---|---|
| `bool key_press const str &Key` | True in the frame the key went down. |
| `bool key_hold const str &Key` | True in every frame it's held. |
| `bool key_release const str &Key` | True in the frame it was let go. |
| `int key_held_for const str &Key` | How long it's been held, in milliseconds. |
| `void on_key handler h`, `str key` | Calls `h` for each key pressed; `key` says which (`"a"`, `" "`, `"left"`). |
| `void on_text handler h`, `str typed` | Calls `h` with what's typed, as it's typed: `typed` is it as the keyboard's layout and Shift make it (`"A"`, `"_"`, `"é"`), for a name to be typed in. A held key repeats here, as typing does; not in `on_key`, nor in `key_press` (a held key is `key_hold`, so a program can count frames for its own repeat, as Kiln's file box does with Backspace). A script types with `type TEXT`. |
| `void on_click handler h`, `void on_mouse_move handler h` | Calls `h` when the window is clicked, or the mouse moves. |
| `int mouse_x`, `int mouse_y` | Where the mouse is, in pixels from the window's top left. |
| `bool mouse_on_shape`, `world.shape shape_at_mouse` | Whether there's a shape under the mouse, and which: the nearest. |
| `void lock_mouse bool On`, `bool mouse_locked` | Hides the mouse and keeps it in the window, for looking round. Escape lets it go. |
| `double mouse_moved_x`, `double mouse_moved_y` | How far the mouse moved in this frame, in pixels: for looking round with a locked mouse. |
| `double mouse_wheel` | How far the mouse's wheel turned in this frame: up (away from you), more than 0. |

The mouse's buttons are read as keys are: `key_hold "mouse left"` (and
`"mouse middle"`, `"mouse right"`) while one's held down, and
`key_press` and `key_release` in the frames it goes down and comes up:
dragging, as a 3D editor's camera is turned.

## Frames and timers

| Member | What it does |
|---|---|
| `void on_frame handler h` | Calls `h` every frame, 60 times a second. |
| `long frame` | How many frames have run. |
| `void pause`, `void resume`, `bool paused` | Stops the frames and timers (the world is still drawn). |
| `void rest_when_idle bool On` | For an editor rather than a game: frames run (`on_frame`, and drawing) only for a moment (a second and a half) after something's done (a key, the mouse, the window shown again), and while a key or button is held, so it costs nothing while it's only looked at. Timers wait while it rests. |
| `void wake` | (Resting) frames for a while more: called each frame while something moves on its own (an animation playing), it keeps them coming. |
| `void every duration Wait, handler h` | Calls `h` every so often: `every time.seconds(2), spawn`. |
| `void after duration Wait, handler h` | Calls `h` once, after a while. |
| `void stop_timers` | Stops them all. |

Timers count frames, so they wait while the world is paused.

## How it's drawn

With **OpenGL** 3.3 (a Mac's 4.1, which has everything 3.3 has): each
shape's surface lit at every pixel, edges smoothed where the graphics card
can, pictures smoothed as they're seen nearer or further. Linux's OpenGL
comes with the desktop (Mesa); a Mac's is built in.

Where there's no OpenGL (over SSH, in a virtual machine without it), Cabby
draws the world itself, the same way, lit the same: slower (fine for a
window 800 by 600 and a few hundred shapes), and with sharper edges and
pictures. `CABBY_WORLD_DRAWING=cabby` asks for that anyway.

Shadows are drawn the same way by both: the world drawn first as the sun
sees it, keeping only how far each place is (a map 2048 by 2048 with
OpenGL, 1024 when Cabby draws), and each pixel in the sun only if nothing
in that map is nearer the sun, looked at nine times round, for a softer
edge.

## Testing a world without a person

With `CABBY_GUI_SCRIPT` set, a world follows a script instead of waiting
for a person, as a [game](game.md#testing-a-game-without-a-person) does,
and frames run only when the script says. The commands are game's
(`frames`, `wait`, `hold`, `release`, `tap`, `key`, `shortcut`, `shot`,
`processes`, `close`), with the mouse's place in the window (`press 120
80` clicks there, `point 120 80` moves there), and:

| Command | Does |
|---|---|
| `look <dx> <dy>` | the mouse moved that far, as a locked mouse is read |
| `wheel <n>` | the mouse's wheel turned that far (up, more than 0) |
| `hold mouse left`, `release mouse left` | a mouse button held down, and let go (`mouse middle`, `mouse right` too) |
| `pixel <x> <y>` | prints the color drawn there: `pixel 160 220: #239024` |

Under a script, Cabby draws the world itself, off screen, so no display is
needed and the picture is the same on every computer, to the pixel:
text over the world is in Cabby's own 8 by 16 font, not the computer's.
(`CABBY_WORLD_DRAWING=opengl` draws it with OpenGL instead, to compare.)

## Not in world yet

* A hero meeting a shape by its own outline (it's a box, a capsule or a
  ball); cloth that meets itself; pieces shaped as the blow broke them
  (they're boxes)
* Sounds placed in the world, louder nearer
* A terminal twin, as tgame is game's
