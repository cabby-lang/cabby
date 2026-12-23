# pdfs — PDF files read

```cabby
use pdfs
```

A PDF's pages drawn as pictures, to show on a canvas or save, and what's
in it: its text, where words are on a page, its links and its contents.
It's for reading PDFs, not making them.

```cabby
use pdfs
use images

int main {
	pdfs.document D = pdfs.open "score.pdf"
	println D.title + ", " + D.pages.text + " pages"
	images.picture First = D.page_picture 0, 2.0
	First.save "first.png"
	return 0
}
```

On Android it's the phone's own PDF renderer: android/README.md says what
it has there.

Pages are counted from 0. Sizes and places on a page are in **points**,
1/72 of an inch, from the page's top left corner (y counting down, as a
canvas's do): an A4 page is 595 by 842, a US Letter page 612 by 792.

| Function | What it does |
|---|---|
| `pdfs.open Path` | A PDF opened (a `pdfs.document`). One that isn't there, isn't a PDF or has a password is a panic, saying why. |
| `pdfs.can_open Path` | Whether it can be opened, without the panic. |
| `pdfs.problem` | Why the last `can_open` said no ("" if it said yes). |

## A document

| Method | What it gives |
|---|---|
| `D.pages` | How many pages it has. |
| `D.page_width Page`, `D.page_height Page` | A page's size, in points. |
| `D.title`, `D.author` | What it says it's called, and who by ("" if it doesn't say). |
| `D.page_picture Page, Scale` | The page drawn on white, an `images.picture`: `Scale` pixels to a point. 1 draws an A4 page 595 pixels across; a canvas on a high-density screen wants twice its size. |
| `D.page_fitted Page, Width, Height` | The page drawn as big as fits in `Width` by `Height` pixels, its shape kept: a thumbnail. |
| `D.page_text Page` | The page's text, as it reads. |
| `D.find Page, Words` | Where `Words` are on the page, capitals not minded: a json list of boxes, `{"x", "y", "width", "height"}`, empty if they aren't there. |
| `D.links Page` | The page's links: a json list of `{"x", "y", "width", "height", "page", "address"}`. `"page"` is the page it goes to (-1 for a web address), `"address"` the web address ("" for a page). |
| `D.outline` | Its contents, if it has them (what a viewer shows at its side): a json list of `{"title", "page", "inside"}`, `"inside"` a list of the same, below it. |

The document is closed when its variable goes; pictures already drawn
from it stay.

A page takes a moment to draw (a page of a score, a few hundredths of a
second; a map, longer), so a viewer draws pages on a worker and hands
each to the window with `tell_picture`. One document is used by one
thread at a time (a worker opens its own, or waits its turn: each
document holds a lock as it's used).

## What it needs

Poppler, which reads PDFs for most of Linux's PDF viewers: on Debian,
`sudo apt install libpoppler-glib8t64`; on Arch, `sudo pacman -S
poppler-glib`; on a Mac, `brew install poppler`. It's loaded when it's
first needed; without it, `pdfs.open` says what to install.
