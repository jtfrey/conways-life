# conways-life

Simplistic implementation of Conway's game of life in C/curses.

The base unit of simulation is a `cell_t`, embodying a spatial position (x,y), a current state, and a next state.  The state is a binary:  `dead` or `live`.

A universe is a list of `live` instances of `cell_t`.  A generation is evolved by first considering each `live` entity's eight (8) adjacent cells (horizontally, vertically, and diagonally):

- If there are 2 or 3 `live` neighbors, the entity's next state is `live`
- Otherwise, the entity's next state is `dead`

As `live` entities are processed new adjacent entities are *activated* in a `dead` state.  All of those entities must also be processed according to a single rule:

- If there are exactly 3 `live` neighbors, the entity's next state is `live`
- Otherwise, the entity's next state is `dead`

Once all `live` and activated entities are processed, `dead` ones can be stripped out of the list.

The list is kept sorted by the triplet (state, y, x); all `live` entities occur first, then all `dead` ones, sorted next by the y- and then x-coordinate.  Lookup of an entity by coordinate is a binary search in the `live` half then a binary search in the `dead` half if not found.

Display to a curses terminal window is accomplished by filtering-out any `live` cells outside the view bounds and drawing a reverse-colored blank space at the (x,y) cooordinate relative to the center of screen for those that remain.

## Keyboard controls

While the simulation is running the following keys can be used:

- `q`/`Q`/`<ESC>` : exit the simulation and print summary
- `-` : double the frequency of screen updates
- `+` : halve the frequency of screen updates
- `s`/`S` : toggle single-stepping mode:  a keypress is required between each generational update

## Example

There are several example initializers included in the source code; by default the code uses the Acorn seed.  This seed stabilizes after 5206 generations and includes several gliders that continue to propagate outwards from the origin.  Running well beyond 5206 and hitting `q` to quit, the following summary is display:

```
Final summary:

UNIVERSE@0x128008000 [ncells=4100, nlive=633, npopmax=1057, gen=7537, x=(-1709,1781), y=(-1831,1831)] {
    { state=1 > 1, y=-1831, x=1759 }
    { state=1 > 1, y=-1831, x=1760 }
    { state=1 > 1, y=-1830, x=1758 }
    { state=1 > 1, y=-1830, x=1760 }
    { state=1 > 1, y=-1829, x=1760 }
    { state=1 > 1, y=-1655, x=-1646 }
    { state=1 > 1, y=-1655, x=-1645 }
    { state=1 > 1, y=-1654, x=-1646 }
    { state=1 > 1, y=-1654, x=-1644 }
        :
```

The population peaked at 1057 `live` cells, and produced the correct stable population of 633.  The program allocated space for 4100 cells, nearly 4x the population maximum:  this reflects the activation of multiple new `dead` cells for each `live` cell as the simulation proceeds, with the ratio `ncells/npopmax` indicative of the overall disperse nature of the system:  a ratio near 1 is highly dense while a ratio closer to 8 is widely dispersed.

Acorn works well with small font sizes and very tall terminal windows to track the full breadth of evolution.
