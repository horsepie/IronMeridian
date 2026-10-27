"""Fixed per-faction palettes. Do not median-cut; snap to these."""

PALETTES = {
    "player": [
        "#12100F",  # outline / deepest
        "#08090B",  # black
        "#1B1E23",  # gunmetal deep
        "#2A2E35",  # gunmetal
        "#3A3F46",  # gunmetal light
        "#555B63",  # metal
        "#6B7480",  # metal highlight
        "#8F8878",  # bone deep shadow
        "#C9C0AE",  # bone mid
        "#E8E2D6",  # bone
        "#F7F3EA",  # bone highlight
        "#8F2E12",  # orange deep shadow
        "#C4401C",  # orange shadow
        "#E8622A",  # orange
        "#FFA45C",  # orange highlight
        "#6FF3FF",  # cyan visor / sensor
    ],
    "enemy": [
        "#12100F", "#0E1010", "#1A1E1A", "#262B25", "#343A31",
        "#474E43", "#5C6556", "#6F7A66", "#8A947C", "#A9B096",
        "#C2C7AE", "#5B1A12", "#8A2417", "#B63A1E", "#E05A2A",
        "#FFD166",
    ],
    "boss": [
        "#0D0B0C", "#141012", "#1E181B", "#2A2226", "#3A2E33",
        "#4E3C42", "#6A5057", "#8C2A22", "#B3362A", "#D94A33",
        "#F26A45", "#FF9A6A", "#E8E2D6", "#A9A28F", "#6B7480",
        "#6FF3FF",
    ],
    "blockout": [
        "#12100F", "#2B2E33", "#3A3F46", "#4A4F57", "#5B6169",
        "#6E747D", "#828994", "#969DA8", "#A8AEB8", "#BCC2CB",
        "#CED3DA", "#E2E6EC", "#F2F4F7", "#8F8878", "#C9C0AE",
        "#E8E2D6",
    ],
}


def hex_to_rgb(value):
    value = value.lstrip("#")
    return tuple(int(value[i:i + 2], 16) for i in (0, 2, 4))
