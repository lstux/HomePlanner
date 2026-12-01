# Poses des mascottes : guide pour les générer

Le code est prêt : quand une image de pose existe, Home l'affiche à la place de l'humeur ; sinon il garde l'humeur (`content`, `bravo`, `think`, `comfort`). On peut donc les ajouter une par une.

## Les 6 poses de départ

| Pose | Fichier | Quand elle apparaît |
|---|---|---|
| `wake` | `<fox\|rabbit>-wake` | étape « Se lever » |
| `eat` | `<fox\|rabbit>-eat` | « Petit-déjeuner » et « À table » |
| `teeth` | `<fox\|rabbit>-teeth` | « Se brosser les dents » (matin et soir) |
| `bath` | `<fox\|rabbit>-bath` | « Douche ou bain » |
| `pyjama` | `<fox\|rabbit>-pyjama` | « Mettre son pyjama » |
| `sleep` | `<fox\|rabbit>-sleep` | accueil la nuit |

Elles ne s'affichent que quand tout va bien (début de routine, en avance ou à l'heure). En retard ou à la fin, c'est l'humeur qui parle : `think`, `comfort` ou `bravo`.

6 poses × 2 personnages × 3 thèmes = **36 images**. Conseil : commencer par Kids (12 images), juger le résultat, puis faire Friends et Roadtrip.

## Méthode (comme pour les planches)

1. Joindre la planche des héros du thème (`docs/illustrations/` du dépôt Slovingo correspondant) **et** l'image `<who>-content.png` du thème (`img/mascots/`) : le visage et les couleurs doivent rester les mêmes.
2. Coller le prompt commun ci-dessous, puis la ligne de la pose.
3. Une image par demande, carrée, fond blanc uni. Relire : mêmes yeux, mêmes oreilles, mêmes couleurs.
4. M'envoyer les PNG nommés `<thème>/<fox|rabbit>-<pose>.png` (ex. `kids/fox-teeth.png`) : je les détoure, les passe en WebP 480 et les liste dans `web/mascots/poses.json`.

## Prompt commun

> Same character as the attached reference image, same face, fur colours, eye colour, proportions and clean cartoon style with a dark outline. Waist-up view, centred, the character fills most of the square frame, plain white background, no text, no letters, no frame, no shadow on the floor. Pose: {POSE}

## Personnages par thème

| Thème | Renard (`fox`) | Hase (`rabbit`) |
|---|---|---|
| `kids` | l'enfant : renard roux, yeux marron, sweat à capuche bleu, bretelles de sac à dos jaunes | Andrea, 11 ans : hase gris-brun, raie blanche du front au museau, T-shirt vert, sacoche jaune |
| `friends` | renard roux, yeux bleus, sweat à capuche bleu, sac à dos jaune | hase tachetée gris-brun, raie blanche, T-shirt vert, sacoche jaune |
| `sk-fr` | Gab, la quarantaine, quelques poils gris aux joues, sweat zippé bleu sur T-shirt blanc, sac à dos aux bretelles jaunes | Andrea adulte, T-shirt vert menthe, sacoche jaune |

Pour les poses `bath`, `pyjama` et `sleep`, la tenue change (le pelage, le visage et les couleurs du pelage restent ceux du personnage).

## Les poses

- **wake** : `just woken up, stretching both arms up high, big yawn with eyes half closed, slightly messy fur, sleepy but cheerful, still in the usual clothes`
- **eat** : `sitting happily, holding a bowl of cereal in one hand and a spoon in the other, cheeks slightly full, content smile`
- **teeth** : `brushing teeth, a toothbrush with a little foam in the mouth, one hand holding the toothbrush, wide cheerful eyes looking at the viewer`
- **bath** : `in a bubble bath up to the shoulders, a pile of white bubbles on the head, a small yellow rubber duck floating in front, relaxed happy smile, only head, shoulders and arms visible`
- **pyjama** : `wearing cosy striped pyjamas, hugging a small teddy bear with one arm, sleepy smile, one hand rubbing an eye`
- **sleep** : `sleeping peacefully, eyes closed, head resting on a white pillow, pulled-up blanket, a faint smile, calm night mood, no text`

## Ensuite

Chaque pose détourée = deux lignes à changer : le fichier WebP dans `web/mascots/<thème>/` et son nom dans `web/mascots/poses.json` (le test automatique vérifie que les fichiers listés existent). D'autres poses suivront le même chemin : une entrée dans `STEP_POSES` de `web/mascots.js`.
