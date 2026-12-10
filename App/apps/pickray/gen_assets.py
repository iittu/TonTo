#!/usr/bin/env python3
"""Pickray texts: the asset blob, plus the ids the C code uses.

Every text is one 48-byte record "LINE 1|LINE 2" (LINE 2 may be empty), in the
order below. The script writes the blob and pickray_text_ids.h (TX_* ids, same
order), so the two never disagree.

Only A-Z, 0-9, space and , . - * are used: the small font has no accents.

Usage: python3 gen_assets.py <out.bin> [pickray_text_ids.h]
"""
import sys

REC = 48
LINE_MAX = 31   # 2 + 4 * 31 = 126 px: the longest line still fits the 128-px screen
ALLOWED = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ,.-*")

UI = [
    ("MENU_HELP", "PARA MOVERSE USA UP Y DOWN|MENU PARA CONFIRMAR"),
    ("MENU_START", "INICIAR"),
    ("MENU_TUTORIAL", "TUTORIAL"),
    ("SUB_HELP", "PRESIONA 1 PARA VOLVER|PARA ENTRAR USA MENU"),
    ("SUB_CONTROLS", "CONTROLES"),
    ("SUB_HOWTO", "COMO JUGAR"),
    ("SUB_BOARD", "PUNTUACIONES"),
    ("CTRL_0", "LOS CONTROLES SON"),
    ("CTRL_1", "* - DISPARAR RAYO"),
    ("CTRL_2", "2 - INGRESAR NUMERO"),
    ("CTRL_3", "5 - EXTRAER NUMERO"),
    ("CTRL_4", "4 - MOVER A LA IZQUIERDA"),
    ("CTRL_5", "6 - MOVER A LA DERECHA"),
    ("CTRL_6", "PRESIONA 1 PARA REGRESAR"),
    ("CTRL_CONT", "PRESIONA CUALQUIER BOTON"),
    ("SIZE_TITLE", "ELIGE EL TAMANO DEL MAPA"),
    ("SIZE_HINT", "DE 3 A 6, LUEGO MENU"),
    ("SIZE_BAD", "TAMANO INVALIDO|MENU PARA REINTENTAR"),
    ("ASK_TUT", "NO HAS VISTO EL TUTORIAL|QUIERES VERLO"),
    ("YES", "SI"),
    ("NO", "NO"),
    ("SCORE", "PUNTUACION "),
    ("STATUS", "MOVIMIENTOS RESTANTES "),
    ("MSG_PICK", "NO HAY NUMERO PARA SELECCIONAR"),
    ("MSG_NOSEL", "NO SE HA SELECCIONADO UN NUMERO"),
    ("MSG_NOSPACE", "NO HAY ESPACIO PARA COLOCARLO"),
    ("MSG_MOVES", "NO TE ALCANZAN LOS MOVIMIENTOS"),
    ("MSG_BOXFULL", "PRIMERO VACIA LA CAJA"),
    ("MSG_LINE", "LA LINEA ESTA VACIA"),
    ("MSG_BONUS", "BONIFICACION"),
    ("TUT_HEAD", "PARA SALIR PRESIONA 1"),
    ("NEW_RECORD", "NUEVO RECORD"),
    ("BOARD_TITLE", "MEJORES PUNTUACIONES"),
    ("BOARD_HELP", "PRESIONA 1 PARA VOLVER"),
]

# The automatic tutorial, one text per slide (slide n = TUT[n-1]).
TUT = [
    "ESTE ERES TU",                                  # 1
    "PARA IR A LA DERECHA|PRESIONA 6",               # 2
    "PARA IR A LA DERECHA|PRESIONA 6",               # 3
    "PARA IR A LA DERECHA|PRESIONA 6",               # 4
    "PARA IR A LA DERECHA|PRESIONA 6",               # 5
    "PARA IR A LA IZQUIERDA|PRESIONA 4",             # 6
    "PARA IR A LA IZQUIERDA|PRESIONA 4",             # 7
    "PARA IR A LA IZQUIERDA|PRESIONA 4",             # 8
    "PARA SACAR UN NUMERO|PRESIONA 5",               # 9
    "PARA SACAR UN NUMERO|PRESIONA 5",               # 10
    "SOLO SE SACA UN NUMERO|A LA VEZ",               # 11
    "", "", "",                                      # 12-14
    "PARA METER UN NUMERO|PRESIONA 2",               # 15
    "PARA METER UN NUMERO|PRESIONA 2",               # 16
    "PARA METER UN NUMERO|PRESIONA 2",               # 17
    "", "", "", "", "",                              # 18-22
    "PARA LANZAR EL RAYO|PRESIONA *",                # 23
    "PARA LANZAR EL RAYO|PRESIONA *",                # 24
    "EL RAYO ELIMINA TODOS|LOS IGUALES DE LA COLUMNA",  # 25
    "", "", "", "",                                  # 26-29
    "CADA RAYO GASTA 10|MOVIMIENTOS, TEN CUIDADO",   # 30
    "", "",                                          # 31-32
]


# The tutorial's 3 x 3 maps (MAP_A..MAP_I, row by row: 0 empty, 1..3 number, 4 = marked).
TUT_MAPS = [
    (1, 2, 3, 1, 1, 2, 0, 3, 0),   # MAP_A
    (1, 2, 3, 1, 1, 2, 0, 0, 0),   # MAP_B
    (1, 2, 3, 1, 1, 2, 0, 0, 3),   # MAP_C
    (1, 2, 3, 1, 0, 2, 0, 0, 3),   # MAP_D
    (1, 2, 3, 1, 0, 2, 1, 0, 3),   # MAP_E
    (4, 2, 3, 4, 0, 2, 4, 0, 3),   # MAP_F
    (4, 2, 3, 4, 0, 2, 0, 0, 3),   # MAP_G
    (4, 2, 3, 0, 0, 2, 0, 0, 3),   # MAP_H
    (0, 2, 3, 0, 0, 2, 0, 0, 3),   # MAP_I
]

# The tutorial's 32 screens: (map, cur, box, prompt, tenms). NOKEY = no prompt, BOX_RAY = the box shows '*',
# tenms = time on the screen in units of 100 ms. The keys are the radio's APP_KEY_* codes.
TUT_STEPS = [
    (0, 0, 0, 255, 16),   # 1
    (0, 0, 0, 6, 16),   # 2
    (0, 1, 0, 255, 16),   # 3
    (0, 1, 0, 6, 16),   # 4
    (0, 2, 0, 255, 16),   # 5
    (0, 2, 0, 255, 16),   # 6
    (0, 2, 0, 4, 16),   # 7
    (0, 1, 0, 255, 16),   # 8
    (0, 1, 0, 255, 16),   # 9
    (0, 1, 0, 5, 16),   # 10
    (1, 1, 3, 255, 16),   # 11
    (1, 1, 3, 255, 8),   # 12
    (1, 1, 3, 255, 8),   # 13
    (1, 2, 3, 255, 16),   # 14
    (1, 2, 3, 255, 16),   # 15
    (1, 2, 3, 2, 16),   # 16
    (2, 2, 0, 255, 16),   # 17
    (2, 2, 0, 255, 8),   # 18
    (2, 1, 0, 255, 8),   # 19
    (3, 1, 1, 255, 8),   # 20
    (3, 0, 1, 255, 8),   # 21
    (4, 0, 0, 255, 8),   # 22
    (4, 0, 0, 255, 16),   # 23
    (4, 0, 0, 14, 16),   # 24
    (5, 0, 254, 255, 16),   # 25
    (5, 0, 254, 255, 8),   # 26
    (6, 0, 254, 255, 8),   # 27
    (7, 0, 254, 255, 8),   # 28
    (8, 0, 254, 255, 8),   # 29
    (8, 0, 254, 255, 20),   # 30
    (8, 0, 0, 255, 16),   # 31
    (8, 0, 0, 1, 16),   # 32
]

NOKEY = 255      # no prompt (PK_NOKEY in the app)
BOX_RAY = 254    # the box shows '*' (PK_BOX_RAY in the app)


def record(text: str, name: str) -> bytes:
    top, _, bottom = text.partition("|")
    for line in (top, bottom):
        if len(line) > LINE_MAX:
            raise SystemExit(f"{name}: line too long ({len(line)}): {line!r}")
        bad = set(line) - ALLOWED
        if bad:
            raise SystemExit(f"{name}: characters outside the font set {bad!r} in {line!r}")
    raw = text.encode("ascii")
    if len(raw) > REC - 1:
        raise SystemExit(f"{name}: record too long")
    return raw.ljust(REC, b"\0")


def main() -> None:
    if len(sys.argv) not in (2, 3):
        raise SystemExit(__doc__)
    names = [n for n, _ in UI] + [f"TUT_{i + 1}" for i in range(len(TUT))]
    texts = [t for _, t in UI] + TUT
    blob = b"".join(record(t, n) for n, t in zip(names, texts))
    # after the texts: the 32 tutorial steps (5 bytes each), then the 9 maps (9 bytes each)
    step_off = len(blob)
    blob += bytes(b for s in TUT_STEPS for b in s)
    map_off = len(blob)
    blob += bytes(b for m in TUT_MAPS for b in m)
    with open(sys.argv[1], "wb") as f:
        f.write(blob)
    if len(sys.argv) == 3:
        with open(sys.argv[2], "w") as h:
            h.write("/* Generated by gen_assets.py: ids of the Pickray texts and the tutorial's offsets. Do not edit. */\n")
            h.write("#ifndef PICKRAY_TEXT_IDS_H\n#define PICKRAY_TEXT_IDS_H\n\nenum {\n")
            for i, n in enumerate(names):
                h.write(f"    TX_{n} = {i},\n")
            h.write(f"    TX_COUNT = {len(names)},\n    TX_NONE = 0xFFFF\n")
            h.write("};\n\n")
            h.write(f"#define PK_TUT_COUNT {len(TUT_STEPS)}\n")
            h.write(f"#define PK_STEP_OFF {step_off}   /* 5 bytes per step: map, cur, box, prompt, tenms */\n")
            h.write(f"#define PK_MAP_OFF {map_off}    /* 9 bytes per map */\n\n#endif\n")
    print(f"{len(names)} texts, {len(blob)} bytes")


if __name__ == "__main__":
    main()
