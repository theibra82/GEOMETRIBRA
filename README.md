# Geo3D Term

Application externe pour NumWorks, écrite en C99. Les calculs supposent un repère orthonormé. Les menus et les calculs utilisent des caractères ASCII pour l'écran de la calculatrice.

## Fichiers

```text
Makefile
build.ps1
README.md
src/
  main.c                  Entrée et métadonnées EADK
  exact_math.h et .c      Fractions, racines et arrondis
  geo3d.h et .c           Exercices, calculs et explications
  ui.h et .c              Navigation, saisie et banque
  render3d.h et .c        Projection et tracé par bandes
  icon.png                Icône RGB 55 × 56
tools/
  nwlink.cjs              Compatibilité de la CLI avec Node.js récent
  icon.cjs                Génération reproductible de l'icône
tests/
  test.c                  Tests du moteur et du rendu
  arm.py                  Scénarios clavier sur le binaire ARM
  unit.py                 Exécution des tests C en émulation
output/
  Geo3DTerm.nwa           Fichier à transférer
```

## Compilation et transfert

Dans le dossier de travail Windows préparé pour cette livraison, ouvrir PowerShell et lancer

```powershell
.\build.ps1 check
```

Le script repère les outils xPack du dossier local `.tools` et utilise le PATH de la session pour les autres dépendances. Il restaure le PATH à la fin. Les outils de compilation volumineux sont exclus du ZIP. Sur un autre ordinateur, installer [GNU Make](https://www.gnu.org/software/make/), [Node.js et npm](https://nodejs.org/) et [Arm GNU Toolchain pour arm-none-eabi](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads), avec Newlib Nano. Mettre les exécutables dans le PATH. Depuis la racine du projet, exécuter

```sh
make build
make check
```

La première compilation récupère `nwlink@0.0.16` via npm. Le Makefile reprend les conventions du [modèle C officiel de NumWorks](https://github.com/numworks/epsilon-sample-app-c). Il utilise les options de cible renvoyées par `nwlink eadk-cflags`, GCC en mode Thumb, le lien relogeable et l'icône créée par `png-icon-o`. Le script Node isole la compatibilité avec la propriété globale navigator des versions récentes de Node. Le fichier `eadk.h` provient du SDK.

- `make check` affiche le nom et vérifie la conversion de l'application en binaire avec une région de RAM de 64 Kio.
- `make clean` supprime le dossier de compilation `output` entier. Garder les documents personnels ailleurs.
- Pour transférer l'application, connecter une calculatrice compatible et sélectionner **Geo3DTerm.nwa** dans [l'espace Applications NumWorks](https://my.numworks.com/apps). Vérifier la liste des applications à conserver avant de valider le transfert. La commande USB `make run` est également disponible.
- Les fichiers `.bin` et `.elf` produits pendant les tests servent à la vérification locale.

## Utilisation

Le chiffre correspondant à une ligne d'un menu l'ouvre directement. Les flèches haut et bas changent de ligne. Gauche et droite changent de page. OK et EXE sont équivalents. BACK revient à l'étape précédente. HOME quitte l'application.

Pour saisir une coordonnée, taper directement sa valeur. Le premier chiffre remplace la valeur sélectionnée. Utiliser la touche moins **avant** le numérateur et la touche division pour une fraction, par exemple `-3/4`. Le dénominateur doit être strictement positif. DEL efface le dernier caractère. Les flèches parcourent les champs. OK passe au suivant et valide l'objet sur le dernier champ. Les champs valent 0 par défaut.

Une droite est donnée par les trois coordonnées de son point A puis celles du directeur u. Un plan est donné par les coefficients a, b, c, d de `a*x + b*y + c*z + d = 0`. La saisie refuse un directeur de droite ou une normale de plan nuls.

| Menu | Calculs disponibles |
| --- | --- |
| 1. Vecteurs et bases | AB, milieu, distance, somme, combinaison, norme, colinéarité, alignement, coplanarité, décomposition |
| 2. Produit scalaire | Produit, orthogonalité, cosinus, degrés et radians, normales et perpendicularité |
| 3. Droites et plans | Construction d'équations et appartenance d'un point |
| 4. Positions et intersections | Deux droites, droite et plan, deux ou trois plans avec réduction de Gauss |
| 5. Projections et distances | Pied du projeté et distance à une droite ou un plan, distance entre plans |
| 6. Sphères, aires et volumes | Centre et rayon, diamètre, triangle, tétraèdre avec pied de hauteur |
| 7. Visualiseur | Repère et objets visibles en banque |
| 8. Banque | Créer, consulter, modifier, afficher, masquer ou supprimer un objet |

Sur une réponse, utiliser les flèches pour lire la suite. **OK** enregistre un objet calculé ou saisi dans l'emplacement choisi. **VAR** pendant la saisie rappelle un objet du même type. Valider ensuite avec OK. La banque contient huit emplacements par type, soit 32 objets pendant la session. En quittant l'application, son contenu est perdu.

La touche **+** depuis une réponse montre les données de l'exercice et ses résultats géométriques. Le menu 7 montre les objets enregistrés et visibles. En vue 3D, utiliser les flèches pour tourner, + et − pour zoomer, OK pour réinitialiser et BACK pour revenir. Les points sont rouges, les vecteurs violets, les droites bleues et les plans verts. Un trait orange relie le point au pied de la projection dans la vue de l'exercice. Les axes indiquent les directions du repère. La caméra adapte l'échelle à la scène. Les plans sont représentés par des portions quadrillées. La vue orthographique et ses arrondis ne servent pas aux tests géométriques.

## Trois vérifications rapides

1. **Norme**. Taper 1 puis 4. Saisir `2/5` pour x, y et z. La réponse est `2*sqrt(3)/5`, soit environ 0,693.
2. **Intersection de trois plans**. Taper 4 puis 4. Entrer successivement `(1,0,0,-1)`, `(0,1,0,-2)`, `(0,0,1,-3)`. La matrice réduite a trois pivots et le point commun est `(1,2,3)`. OK permet de le conserver.
3. **Tétraèdre**. Taper 6 puis 4. Prendre A à l'origine et B, C, D aux extrémités des trois vecteurs unitaires, dans cet ordre. La base a pour aire 1/2, le pied H est A, la hauteur vaut 1 et le volume vaut 1/6. Faire défiler la réponse avec la flèche bas.

## Choix mathématiques et limites

- Une fraction est réduite par PGCD, avec dénominateur positif. Les opérations utilisent le domaine symétrique de −(2⁶³−1) à 2⁶³−1. Si un intermédiaire dépasse la capacité, un message remplace le résultat. Des données dont le résultat réduit serait représentable peuvent donc dépasser la capacité pendant un calcul.
- Les racines extraient les facteurs carrés du numérateur et du dénominateur. Un produit trop grand pour le radicande est conservé sous forme factorisée. Les angles utilisent le signe du produit scalaire et la racine du carré du cosinus. Les décimales sont arrondies au millième.
- Les tests exacts portent sur des fractions. Dans les formules de l'écran, `u x v` désigne le vecteur des trois mineurs signés, `u.v` le produit scalaire. Le test de coplanarité et la décomposition sont distincts quand les deux premiers vecteurs sont liés.
- Le rendu clippe les segments par Cohen–Sutherland, puis applique Bresenham dans des bandes RGB565 de 320 × 12 pixels. Aucun tampon plein écran ni allocation dynamique dans les sources de l'application.

## Tests

Sur la machine de développement, la compilation utilise GCC ARM xPack 15.2.1, GNU Make 4.4.1 et Node.js 26.15.1. Pour rejouer les essais ARM dans un environnement Python avec pip et la chaîne ARM dans le PATH

```sh
python -m pip install unicorn==2.1.4 pyelftools==0.32
make test-arm
```

Avec un compilateur C99 natif et la bibliothèque mathématique, `make test HOSTCC=gcc` exécute aussi les tests C sur l'hôte. Cette cible est facultative. Les tests de livraison ont utilisé la cible ARM.

La cible `test-arm` exécute l'ELF lié par nwlink et simule les cinq appels d'affichage, de clavier et de temporisation. Les 51 scénarios de calcul couvrent les 33 entrées et des cas particuliers. S'y ajoutent un parcours banque et 3D, la validation des fractions, des tests C sur 62 500 jeux de fractions, 80 000 racines, des systèmes, des projections et le rendu de 32 objets.

Mesures sur l'ELF de cette livraison avec une région de 65 536 octets. Les sections de données et BSS totalisent 34 560 octets. Le maximum observé avec la pile est de 40 728 octets dans les scénarios d'interface simulés. Cette mesure exclut le travail interne du micrologiciel. La fluidité, la réaction des touches physiques et la compatibilité avec une version particulière d'Epsilon restent à vérifier sur la calculatrice.
