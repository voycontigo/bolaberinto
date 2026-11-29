# BOLABERINTO

Juego de canales para Android y Game Boy Advance. Cada push a main compila con GitHub Actions y publica en Releases:

- `Bolaberinto-vN.apk`: versión Android (WebView, el juego está en `app/src/main/assets/index.html`).
- `Bolaberinto-vN.gba`: versión GBA en C (`gba/`), con los mismos niveles que la de Android. Va en cualquier emulador de GBA (por ejemplo, en la consola R36S).

Controles GBA: cruceta para mover, A para girar, START para rodar, B para reiniciar, R para otro tablero y SELECT para el menú.
