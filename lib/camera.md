# camera — cameras: pictures, live views and their settings

```cabby
use camera
```

The cameras there are, the sizes their pictures come at, their settings
(brightness, contrast, exposure, focus and the rest each camera has), a
picture taken, and pictures one after another for a live view in a
window. And the camera chosen to use, with settings kept for it, which
Cabsettings' Camera page sets and any Cabby program can ask for.

| System | Cameras |
|---|---|
| Linux | Video4Linux (`/dev/video0`): webcams, a laptop's own, capture cards |
| Android | the phone's, through Camera2 (`"0"`, `"1"`): front and back, pictures upright; `brightness`, `auto_exposure`, `torch` |
| a Mac | not yet |

`CABBY_CAMERA_TEST=1` adds a pretend camera, `"test"` ("Test pattern"):
coloured bars that move, with brightness, contrast, saturation and an
automatic exposure switch. A program can be tried with it where there's
no camera, and its tests use it. `CABBY_CAMERA_TEST=only` lists it alone,
without this computer's own cameras, so a test sees the same cameras on
any computer.

<!-- check -->
```cabby
use camera
use images

int main {
	for C in camera.cameras {
		println C.name, "at", C.path, "sizes:", C.sizes
	}
	camera.device Mine = camera.chosen
	if Mine.path == "" {
		println "no camera here"
		return 0
	}
	Mine.set "brightness", 10
	images.picture P = camera.take_picture Mine.path
	if !P.is_empty {
		P.save "snapshot.png"
	}
	return 0
}
```

## The cameras

| Call | What it gives, or does |
|---|---|
| `camera.cameras` | the cameras there are now, each a `camera.device` |
| `D.name` | its name: `"Integrated Camera"`, `"HD Pro Webcam C920"` |
| `D.path` | where it is: `"/dev/video0"` |
| `D.sizes` | the sizes its pictures come at, biggest first: `{"1920x1080", "1280x720", "640x480"}` |

A webcam often has two devices; only the one that gives pictures is
listed.

## Settings

| Call | What it gives, or does |
|---|---|
| `D.controls` | its settings as they are now, each a `camera.control` |
| `D.get Name` | one setting's value (-1 if it hasn't one by that name) |
| `D.set Name, Value` | changes one: `false` if it hasn't one by that name, or the value's out of range |

A setting's name is the camera's own, in lower case with `_` for spaces:
`"brightness"`, `"contrast"`, `"saturation"`, `"sharpness"`,
`"auto_exposure"`, `"exposure_time_absolute"`, `"focus_automatic_continuous"`,
`"focus_absolute"`, `"white_balance_automatic"`, `"power_line_frequency"`.
A `camera.control` says its `name`, its `kind` (`"number"`, `"switch"` or
`"choice"`), `least`, `most` and `step`, `first` (what it starts as) and
`value`; a choice's `choices` and `choice_values` say what each of its
values means (`"manual_mode"` is 1, `"aperture_priority_mode"` 3).

A camera forgets what's set when it's unplugged or the computer starts
again. Settings kept with `camera.keep` are set again by
`camera.apply_kept`, which Cabpatch runs as the desktop starts.

## The camera chosen, and settings kept

Kept in `~/.config/cabby/camera`, by each camera's name (which stays
when its `/dev/video` number changes).

| Call | What it gives, or does |
|---|---|
| `camera.chosen` | the camera chosen to use, if it's here; else the first there is (its `path` is `""` if there's none) |
| `camera.choose Name` | chooses one, by its name |
| `camera.keep Name, Setting, Value` | keeps a setting for a camera, and sets it now if it's here |
| `camera.kept Name, Setting` | a kept setting (-1 if none is) |
| `camera.forget Name` | its kept settings forgotten |
| `camera.apply_kept` | every kept setting set on the cameras here now; how many were |

## Pictures

| Call | What it gives, or does |
|---|---|
| `camera.take_picture Path` | a picture, at the camera's biggest size, once it's settled (a few let go by first, for its exposure); empty if it couldn't |
| `camera.stream S` then `S.open Path, Width, Height` | the camera open for pictures about that size (the nearest it has); `false` if it couldn't be (in use by another program, or not a camera) |
| `S.width`, `S.height` | the size it's giving them at |
| `S.next Milliseconds` | the next picture, waiting up to that long for it; empty (`is_empty`) if none came |
| `S.close` | closes it (as it goes, too) |

A live view asks for the next picture each time it's drawn:

```cabby
use gui
use time
use camera
use images

object live : gui.window {
	gui.canvas C
	camera.stream S
	images.picture Now

	void build {
		set_title "Camera"
		set_size 660, 500
		C = add_canvas 640, 480
		C.on_draw draw
		camera.device Mine = camera.chosen
		S.open Mine.path, 640, 480
		every time.milliseconds(33), grab
	}

	void grab {
		images.picture P = S.next 0
		if !P.is_empty {
			Now = P
			C.redraw
		}
	}

	void draw {
		if !Now.is_empty {
			C.picture 0, 0, Now
		}
	}
}
```

Pictures come as YUYV where the camera has the size asked for that way,
else as MJPEG (each one a JPEG, read by libjpeg-turbo where it's here):
most webcams' bigger sizes are MJPEG only.
