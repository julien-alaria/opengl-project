# Projet OpenGL en C

Projet avec OpenGL 3.3 en C.
Fonctionne sous Windows (MSYS2 UCRT64) et Linux.

## Etapes
- [x] 1. Un triangle coloré
- [] 2. Un carré texturé
- [] 3. Un cube 3D qui tourne (matrices, caméra, perspective)
- [] 4. Une petite scene (eclairage, deplacement, clavier/souris)
- []. 5. Projet Final (Visualiser de model 3D ou mini-jeu)

## Fichiers

- `main.c` : le code du programme
- `CMakeLists.txt` : la configuration de la compilation
- `README.md` : ce fichier pour infos sur le projet

## Installation sous Windows (MSYS2 UCRT64)

1. Installer **MSYS2** : https://msys2/org
2. Ouvrir le terminal **MSYS2 UCRT64** depuis le menu demarrer
3. Installer les outils et les bibliotheques:

```bash
pacman -S mingw-w64-ucrt-x86_64-toolchain \
          mingw-w64-ucrt-x86_64-cmake \
          mingw-w64-ucrt-x86_64-ninja \
          mingw-w64-ucrt-x86_64-glfw \
          mingw-w64-ucrt-x86_64-glew
```
## Installation sous Linux

```bash
sudo apt install build-essential cmake ninja-build libglfw3-dev libglew-dev
```

## Compilation et lancement

Depuis le dossier du projet, la compilation est la meme sur les deux systemes:

```bash
cmake -S . -B build -G Ninja
cmake --build build
```
 
Lancement :
 
./build/triangle.exe    # étape 1 (Windows)
./build/carre.exe       # étape 2 (Windows)
./build/cube.exe        # étape 3 (Windows)

./build/triangle        # étape 1 (Linux)
./build/carre           # étape 2 (Linux)
./build/cube            # étape 3 (Linux)

Appuier sur **Esc** pour quitter.

![presentation](assets/triangle_opengl.png)