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

## Méthode : une conversation par personnage et par thème

6 conversations ChatGPT (3 thèmes × renard ou hase), chacune avec ses 6 poses. La planche et l'image `content` ne sont jointes qu'une fois, au début de la conversation :

1. Ouvrir une conversation, y joindre la planche des héros du thème (`docs/illustrations/` du dépôt Slovingo correspondant) **et** l'image `<who>-content.png` du thème (`img/mascots/`), puis coller le **prompt d'ouverture** (ci-dessous) ;
2. pour chaque pose, coller seulement la ligne de la pose (« Même personnage, nouvelle pose : … ») ;
3. une image par demande, carrée, fond blanc uni. Relire : mêmes yeux, mêmes oreilles, mêmes couleurs ;
4. m'envoyer les PNG, nommés `<thème>/<fox|rabbit>-<pose>.png` (ex. `kids/fox-teeth.png`) : je les détoure, les passe en WebP 480 et les liste dans `web/mascots/poses.json`.

La page des prompts (artefact « Poses des mascottes de Home ») suit cet ordre, avec une case par pose.

## Prompt d'ouverture (une fois par conversation)

> The attached images are: image 1 = the character sheet of the course; image 2 = the current mascot picture of this character, in a neutral happy pose. I will ask for new poses of THIS character, one per message. Always draw EXACTLY the same character as in image 2: same face, fur colours, eye colour, proportions and clean cartoon style with a dark outline. Do not copy the layout of image 1. Every image: square 1:1 (1024x1024), waist-up, centred, the character filling most of the frame, plain pure white background (#FFFFFF), no shadow, no frame, no text, no letters, no numbers. Wait for my first pose.

## Chaque pose (un message par image)

> Same character. New pose: {POSE}. {TENUE}

## Personnages par thème

| Thème | Renard (`fox`) | Hase (`rabbit`) |
|---|---|---|
| `kids` | l'enfant : renard roux, yeux marron, sweat à capuche bleu, bretelles de sac à dos jaunes | Andrea, 11 ans : hase gris-brun, raie blanche du front au museau, T-shirt vert, sacoche jaune |
| `friends` | renard roux, yeux bleus, sweat à capuche bleu, sac à dos jaune | hase tachetée gris-brun, raie blanche, T-shirt vert, sacoche jaune |
| `sk-fr` | Gab, la quarantaine, quelques poils gris aux joues, sweat zippé bleu sur T-shirt blanc, sac à dos aux bretelles jaunes | Andrea adulte, T-shirt vert menthe, sacoche jaune |

Pour `wake`, `eat` et `teeth`, la tenue habituelle reste (`TENUE` = « Keep the usual clothes. »). Pour `bath`, `pyjama` et `sleep`, elle change (`TENUE` = « Different outfit for this pose, but the face, the fur and the fur colours stay exactly the same. »).

## Les poses

- **wake** : `just woken up, stretching both arms up high, big yawn with eyes half closed, slightly messy fur, sleepy but cheerful, still in the usual clothes`
- **eat** : `sitting happily, holding a bowl of cereal in one hand and a spoon in the other, cheeks slightly full, content smile`
- **teeth** : `brushing teeth, a toothbrush with a little foam in the mouth, one hand holding the toothbrush, wide cheerful eyes looking at the viewer`
- **bath** : `in a bubble bath up to the shoulders, a pile of white bubbles on the head, a small yellow rubber duck floating in front, relaxed happy smile, only head, shoulders and arms visible`
- **pyjama** : `wearing cosy striped pyjamas, hugging a small teddy bear with one arm, sleepy smile, one hand rubbing an eye`
- **sleep** : `sleeping peacefully, eyes closed, head resting on a white pillow, pulled-up blanket, a faint smile, calm night mood, no text`

## Ensuite

Chaque pose détourée = deux lignes à changer : le fichier WebP dans `web/mascots/<thème>/` et son nom dans `web/mascots/poses.json` (le test automatique vérifie que les fichiers listés existent). D'autres poses suivront le même chemin : une entrée dans `STEP_POSES` de `web/mascots.js`.
