# Render e video del montaggio

Partono dagli STL in `custodia/` e `componenti/`; l'ESP32-C3 e le viti sono modelli semplificati (`asm.py`).
Posizioni ricavate dai file `.sc` in `test/` (coperchio, staffe allineate ai fori delle colonnine, OLED, touch, matrice).

    python3 -m venv .venv && .venv/bin/pip install trimesh pyvista imageio imageio-ffmpeg manifold3d==3.3.2 scipy networkx
    cd hardware/render/script
    ../../../.venv/bin/python renders.py ..          # immagini
    ../../../.venv/bin/python video.py ../raw.mp4     # video (poi ffmpeg -crf 23 per ridurlo)
