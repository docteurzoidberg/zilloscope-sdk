# Polices

Polices communes aux afficheurs. Elles ne sont **pas** sous la licence MIT du dépôt : chacune garde la sienne,
y compris dans sa conversion en C++ par `tools/make_font.py` (`components/zilloscope_fonts/font_*.h`).

| Fichier | Police | Auteur | Licence | En-tête généré |
|---|---|---|---|---|
| `PressStart2P-Regular.ttf` | Press Start 2P 2.14 | © 2012 Cody « CodeMan38 » Boisclair, nom réservé « Press Start 2P » | SIL Open Font License 1.1 : `OFL-PressStart2P.txt` | `font_press_start_8.h` |
| `8-bit-hud.ttf` | 8-bit HUD 1.0 | © 2018 lSPl, faite avec FontStruct ([page de la police](https://fontstruct.com/fontstructions/show/1558832/8-bit-hud)) | SIL Open Font License 1.1 : `OFL-8-bit-HUD.txt` | `font_hud_5.h` |
| `pixelmix.ttf` | pixelmix | © 2012 Andrew Tyler ([andrewtyler.net](http://www.andrewtyler.net)) | Creative Commons BY-NC-ND 3.0 US (non commerciale) : `LICENSE-pixelmix.txt`, voir ci-dessous | `font_pixelmix_8.h` |

Les auteurs et les licences sont ceux de la table des noms de chaque fichier TTF.

## pixelmix

pixelmix, © 2012 Andrew Tyler ([andrewtyler.net](http://www.andrewtyler.net)), est sous licence
[Creative Commons Attribution - Pas d'utilisation commerciale - Pas de modification 3.0 États-Unis](https://creativecommons.org/licenses/by-nc-nd/3.0/us/)
(CC BY-NC-ND 3.0 US), d'après la table des noms du fichier. Avis : `LICENSE-pixelmix.txt`.

- `pixelmix.ttf` est le fichier d'origine, **non modifié**.
- `components/zilloscope_fonts/font_pixelmix_8.h` en est la **conversion de format** pour le microcontrôleur
  (glyphes rendus à 8 px, un bit par point, par `tools/make_font.py`) : la section 3 de la licence permet « les
  modifications techniquement nécessaires pour exercer ces droits sous d'autres formes et formats ». Ni les dessins
  des glyphes ni le nom de la police ne sont changés.
- **Usage non commercial seulement.** Pour un usage commercial (par exemple un afficheur vendu avec ce firmware),
  il faut la licence commerciale de l'auteur, ou une autre police : `fonts::PIXELMIX_8` ne sert qu'aux écrans de
  Megazillo (`projects/megazillo/esphome/components/megazillo_screens/` : horloge, notification, météo, OTA, hors
  ligne).
