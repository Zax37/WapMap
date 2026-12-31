-- For the select button: which objects don't go along with a structure that others stand on. These are parts of names of logics.
return {
    -- They only show a picture or play a sound. They go along if they stand right on it; those that hang higher, like a torch over a
    -- platform, belong to the wall behind them.
    pictures = { "Candy", "DoNothing", "AniCycle", "AmbientSound" },
    -- They hang in the air on their own. They always stay, and so does everything over them, like a treasure over a crumbling peg.
    platforms = { "TogglePeg", "CrumblingPeg", "Elevator", "SteppingStone", "BreakPlank", "WaterRock", "Rope", "Hook" },
    -- Images of what grows out of a tile and is made of pieces that stand on each other. They go with the tile under the lowest one.
    stacks = { "LEVEL_TREETRUNK", "LEVEL_PALM" },
}
