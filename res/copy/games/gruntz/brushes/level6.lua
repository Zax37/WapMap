return include("terrain") {
    corners = "straight",
    tiles = include("area6tiles"),
    flatDirt = true,
    onDirt = { 40, 43, 45, 50, 63, 68, 100, 103, 105, 127, 132, 137, 144, 147, 148, 153, 170, 175, 176, 179 },
}
