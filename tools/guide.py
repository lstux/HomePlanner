import html
O="https://lstux.github.io/HomePlanner/"
G="https://github.com/lstux/HomePlanner"
# (id, titre court, détail HTML) ; kind do = à faire, test = à vérifier
S=[]
def sec(anchor,title,intro,items): S.append((anchor,title,intro,items))
def do(i,t,d=""): return ("do",i,t,d)
def test(i,t,d=""): return ("test",i,t,d)
def code(*l): return "<pre><code>"+html.escape("\n".join(l))+"</code></pre>"

sec("nouveau","★ · Nouveautés à tester","La centrale (T-HMI ou C6, à flasher), puis la montre (à reflasher), l'agenda et le mode paysage. Tes coches sont gardées.",[
 do("pa0","Mettre à jour la centrale (0.18.1)","Une dernière fois par USB pour avoir le retour arrière automatique (le bootloader ne s\'écrit que par câble) ; ensuite tout se fait depuis l\'app. La principale d\'abord (elle doit accepter les courses cochées par un satellite). Page de flash, menu de ta centrale, « Erase device » décochée. Les appareils déjà appairés restent : le plus ancien devient admin, les autres choisissent qui ils sont (voir « Utilisateurs »). Les téléphones et la montre n\'ont pas à se réappairer."),
 test("t5d","T5 e-paper : mise à jour par Wi-Fi","Flasher une fois la 0.35.3 par USB (la mise à jour Wi-Fi de la 0.35.0 et de la 0.35.1 plante ; la 0.35.2 ne rafraîchissait plus l\'écran). Ensuite, publier une version suivante et lancer la mise à jour depuis l\'application ou la page de la centrale : l\'écran affiche « Mise à jour » puis redémarre sur la nouvelle version, sans plantage. Pendant le téléchargement l\'écran n\'affiche plus le pourcentage."),
 test("t5c","T5 e-paper : netteté de l\'heure et contraste","Après mise à jour (0.35.1) : l\'heure ne doit plus laisser de traces (seule la zone qui change clignote brièvement, une fois par minute) et les mascottes doivent ressortir davantage. Dire si le clignotement de l\'heure gêne, et si les mascottes sont encore pâles (une essai de table d\'écran ED047TC2 suivra)."),
 test("t5b","T5 e-paper : images rémanentes","Après mise à jour (0.34.1), laisser l\'écran tourner une soirée : l\'heure et les cartes doivent rester nettes. L\'écran clignote (effacement complet) à chaque changement d\'onglet et toutes les 10 mises à jour de l\'heure. Dire si c\'est lisible ou si ça clignote trop."),
 test("t5","LilyGo T5 4,7″ e-paper : première version","Flasher la carte depuis la page de flash (menu « Centrale · LilyGo T5 4,7″ »), Erase device coché la première fois. L\'écran clignote au démarrage (effacement), puis affiche l\'accueil en pleine résolution en une à deux secondes : heure, agenda, météo des jours suivants, courses et tâches avec leurs noms. Parcours les onglets (météo sur une seule page, agenda sur deux colonnes, routine à trois enfants) et dis ce qui est trop petit ou trop pâle. Regarde la série (115200) : « [TOUCH] » dit si un panneau tactile répond, « [EPD] update … ms » donne le temps de chaque rafraîchissement. Les boutons du côté : IO39 onglet précédent, IO34 onglet suivant, IO35 page suivante (il remplace BOOT : appui long = oubli du Wi-Fi ; note si l\'un ne répond pas). Appairer un téléphone et cocher un article doit marcher comme sur les autres centrales. Si l\'écran est à l\'envers : ⚙️ → Appareils → « Écran retourné »."),
 test("ecr1","Écran de routine de la C6 : poses et étape finale","Pendant une routine du matin : la mascotte change avec l\'étape en cours (se lever, petit-déjeuner, dents, douche), puis redevient l\'humeur (content, bravo…) quand tu es en retard ou aux autres étapes. Sous l\'heure : le nom de l\'étape finale (« Chaussures et manteau ») et dessous « à 08h22 ». Rien n\'est coupé sur les côtés ; un nom trop long finit par « ... ». Seules les poses du thème Enfants sont dans la centrale."),
 test("todo1","À faire : liste partagée avec notes","Onglet 📝 À faire : ajouter trois tâches, cocher l\'une (elle passe en bas, barrée), ajouter une note avec 📝 (touche Entrée pour valider, Maj+Entrée pour une nouvelle ligne), retirer une tâche, « Retirer les tâches terminées ». Sur un 2e téléphone (après synchro) : mêmes tâches et mêmes notes. Accueil : la carte « 📝 À faire » liste les premières tâches restantes."),
 test("pz1","Pause des routines","Réglages → Routines : cocher « Mettre les routines en pause » et, si besoin, choisir « Jusqu\'au » (date incluse). La page Routine affiche « Routines en pause » avec un bouton « Reprendre », l\'accueil n\'annonce plus de routine, et les centrales (après mise à jour 0.35.0) restent sur l\'accueil normal, sans mode routine. Le lendemain de la date, tout reprend seul. Décocher (ou « Reprendre ») remet les routines tout de suite."),
 test("rt2","Routine : bouton « Fait » et jauge","Page Routine : un gros bouton « ✓ Fait : étape » valide l\'étape en cours sans faire défiler la liste (cocher dans la liste marche toujours). La jauge d\'avance : le point montre où tu en es entre « En retard », « À l\'heure » (petit repère au milieu) et « En avance », avec l\'écart en minutes au-dessus. Plus lisible qu\'avant ? Sinon dire ce qui gêne."),
 test("todo2","À faire : réorganiser par glisser-déposer","Onglet « À faire » : attraper la poignée ⠿ d\'une tâche (doigt ou souris) et la glisser plus haut ou plus bas, la page défile près des bords. Les autres appareils la voient à la bonne place à la synchro. Les tâches faites restent en bas et n\'ont pas de poignée. Au clavier : poignée sélectionnée puis flèches haut et bas. Le texte et la note restent modifiables d\'un toucher."),
 test("met1","Météo détaillée","Onglet Météo (ville choisie) : au moment, vent et rafales, humidité, pression, UV, pluie du jour, lever et coucher ; « Prochaines heures » (courbe, icône, pluie, à faire défiler) avec la plage de pluie ; 7 jours avec la barre de température, un toucher déplie le détail (pluie ou neige, vent max, UV, soleil). Hors ligne : la dernière prévision reste affichée. Le conseil de la mascotte parle aussi du vent fort et du soleil fort. Sur ordinateur : deux colonnes, rien qui déborde."),
 test("ota1","Mise à jour par la centrale elle-même","Après la 0.17.0 et la publication d\'une version plus récente : ⚙️ → Appareils (téléphone admin), « Mettre à jour → x.y.z » : « La centrale télécharge… » puis « Redémarrage… », sans que le téléphone envoie le fichier. L\'écran d\'infos (bouton BOOT, ou « Infos » sur la T-HMI) affiche « 0.17.0 > x.y.z dispo » au plus tard 2 min après le démarrage. Série : <code>update-check</code> puis <code>update</code> font la même chose ; <code>[UPDATE] new firmware kept</code> 30 s après le redémarrage."),
 test("ota2","Mises à jour la nuit","Cocher « Mises à jour automatiques la nuit » (⚙️ → Appareils, admin) puis fermer les réglages. Le lendemain matin, les centrales ont la dernière version publiée (chacune entre 3 h et 4 h 30). Décoché : rien ne bouge la nuit."),
 test("ota3","Retour arrière automatique","Facultatif. Mettre à jour une centrale puis couper la box Internet avant qu\'elle ait redémarré : sans Wi-Fi pendant 3 min, elle affiche « Retour à la version précédente » et repart sur l\'ancienne ; la nuit, elle ne retente pas cette version (un admin peut la relancer à la main)."),
 test("t1","Mascottes et couleurs, séparées","⚙️ → Moi → « Apparence de cet appareil » : deux choix indépendants. « Mascottes » : Kids, Friends, Roadtrip (les images changent aussitôt sur l\'accueil, la routine, la météo et l\'écran « en route »). « Couleurs » : vert, bleu, bordeaux, violet, turquoise, rose (barre du haut, boutons, jauge). Essayer par exemple mascottes Friends avec couleurs rose, puis changer seulement les couleurs : les mascottes ne bougent pas. Un téléphone déjà réglé garde les couleurs de sa série d\'avant tant qu\'on n\'en choisit pas d\'autres. Le choix reste sur ce téléphone. Hors ligne, ça doit continuer à marcher (ouvrir l\'app une fois en ligne après la mise à jour)."),
 test("t2","Poses Kids et Friends : une par étape","Thème Kids puis Friends (⚙️ → Moi). Matin : « Se lever » (il s\'étire et bâille), « Petit-déjeuner » (le bol de céréales), « Se brosser les dents » (la brosse à dents). Soir : « Douche ou bain » (les bulles et le canard), « Mettre son pyjama » (pyjama rayé et ourson), « À table », « Se brosser les dents ». L\'accueil la nuit montre la pose « dort ». En retard ou à la fin, c\'est l\'humeur (pas la pose). Roadtrip garde l\'humeur normale : pas encore de poses."),
 test("d1","T-HMI : les onglets et l'accueil","Accueil : heure, date, mascotte, météo d'aujourd'hui et de demain, agenda, puis les courses (ou les poubelles à sortir). Toucher la météo, l'agenda, les courses ouvre l'écran correspondant ; les cinq onglets du bas répondent bien au doigt, aussi près des bords."),
 test("d11","ONX : accueil en 480x320 et fond qui suit l\'heure","Sur l\'ONX3248G035, l\'accueil est dessiné pour son écran (et non agrandi de 320x240) : à gauche l\'heure, la date et la mascotte ; à droite la météo avec une grande icône (température du moment, min/max, ciel ou pluie), demain ou la maison (capteur) ; l\'agenda ; puis deux cartes : poubelles ou courses, et À faire (nombre de tâches ouvertes). Toucher une carte ouvre l\'onglet. Le fond de tous les écrans (T-HMI aussi) change avec l\'heure : pêche au lever, bleu clair à midi, doré l\'après-midi, rose au coucher, indigo la nuit ; la pluie le grise et le bleuit, l\'orage l\'assombrit, la neige l\'éclaircit. Il se met à jour toutes les 10 minutes."),
 test("d12","ONX : agenda, météo, courses, À faire et routine en 480x320","Sur l\'ONX3248G035, les autres onglets sont eux aussi dessinés pour l\'écran. Agenda : le jour à gauche (une fois par groupe), les rendez-vous à droite, l\'heure en premier, jusqu\'à six lignes par page. Météo, page 1 : le ciel en grand avec la température, le ressenti, l\'humidité, le vent et la pression, puis huit créneaux de deux heures ; page 2 : une ligne par jour (ciel, min/max, pluie en % et mm, vent), puis le soleil, l\'indice UV et la maison. Courses : deux colonnes et cinq rangées, noms moins coupés. À faire : cartes plus hautes. Routine : quatre étapes par enfant au lieu de trois. La T-HMI et la petite carte gardent leurs dispositions."),
 test("c3o","ESP32-C3 super mini + OLED : première version","Flasher depuis la page de flash (menu « Centrale · ESP32-C3 super mini + OLED »), Erase device coché la première fois. Moniteur série à 115200 : « [OLED] SSD1306 ready » si l\'écran répond (écran noir malgré tout : c\'est peut-être un SH1106, taper « pins chip=1106 ») ; sinon taper « pins » pour voir les broches, puis « pins sda=… scl=… » avec ton câblage (la carte redémarre), et pareil pour la carte SD (sck, miso, mosi, cs) et les boutons (ok, back, up, down). Vérifier : la veille (mascotte et heure), OK montre les infos puis revient, retour ramène à l\'accueil, appui long sur OK éteint l\'écran, la routine avec sa jauge, l\'appairage d\'un téléphone, la carte SD (« SD OK » dans les infos)."),
 test("msg1","Messagerie du foyer","Deux téléphones appairés, identités choisies et validées (un adulte, un enfant). Onglet 💬 Messages : l\'adulte voit Foyer, Adultes et une conversation par personne ; l\'enfant voit Foyer et les conversations privées, pas Adultes. Écrire dans Foyer depuis l\'un : le message arrive sur l\'autre en moins d\'une minute (tout de suite si l\'onglet est ouvert), avec une pastille de non-lus sur l\'onglet. L\'ouvrir : « Lu par … » apparaît sous le message chez l\'auteur. Mode avion : écrire, le message reste « En attente d\'envoi », puis part au retour du réseau. Supprimer un de ses messages : il disparaît chez l\'autre ; le bouton n\'existe pas sur les messages des autres. Avec le relais réglé : même chose en 4G."),
 test("r1","Accès hors de la maison (relais)","Prérequis : le relais installé sur ton serveur (paquet deb/rpm/tar.gz du dossier server/, voir son README) avec un foyer créé (« household add »). Sur la WebApp, chez toi, avec un compte admin : ⚙️ → Appareils → « Accès hors de la maison (relais) » : adresse https du relais, identifiant du foyer et secret, puis Enregistrer ; au bout de quelques secondes l\'état passe à « Relais joint il y a … s ». Sur T-HMI, ONX et C6 (centrale principale ; la C6 est un essai de taille, jamais testée en vrai : surveille qu\'elle ne redémarre pas). Ensuite, coupe le Wi-Fi du téléphone (4G) : la synchro doit marcher et afficher « Synchronisé à distance (par le relais) ». Éteins la centrale : message « La centrale est hors ligne ». Le jumelage d\'un nouvel appareil et la mise à jour du firmware ne fonctionnent que chez toi."),
 test("d10","T-HMI et ONX : sept onglets et « À faire »","Barre du bas : Accueil, Météo, Agenda, Routine, Courses, À faire, Plus. Sur la T-HMI (320 px) seuls les icônes et le nom de l\'onglet ouvert s\'affichent ; sur l\'ONX tous les noms. Onglet À faire : les tâches de la liste « À faire » de l\'appli, une par ligne ; toucher coche ou décoche (l\'appli suit). Ajouter une tâche depuis le téléphone : elle apparaît au prochain rafraîchissement ; sur un satellite aussi. Accueil : liserés de couleur sur les cartes, disques de ciel colorés sur la météo."),
 test("d9","T-HMI et ONX : météo détaillée","Plus → Météo (ville choisie dans l\'appli, centrale en ligne). Page 1 : température et ciel du moment, ressenti, humidité, vent et pression, puis les prochaines heures de deux en deux (6 colonnes, 8 sur l\'ONX) avec la probabilité de pluie en barre. Page 2 (flèches en bas) : les 5 jours avec min/max et barre de pluie, puis lever/coucher du soleil, UV, vent max, pluie du jour et la ligne « Maison » si un capteur est branché. Si la météo détaillée manque, l\'écran d\'avant (aujourd\'hui et demain) reste affiché. La C6 n\'a pas ce détail."),
 test("d8","T-HMI et ONX : la mascotte de l\'accueil suit la routine","Pendant une routine (matin ou soir) : sur l\'onglet Accueil, la mascotte de gauche prend la pose de l\'étape à faire du premier enfant : se lever, petit-déjeuner ou repas, dents, douche (bain), pyjama. Elle change quand on coche l\'étape. Si le premier enfant est en retard, ou si l\'étape n\'a pas de pose, c\'est la mascotte habituelle. La nuit hors routine (après 21 h), la mascotte dort. Renard et hase alternent comme avant selon l\'heure."),
 test("d2","T-HMI : plages d'extinction",'⚙️ → Appareils → sous la T-HMI, « Écran : extinction » : régler une plage qui commence dans 2 minutes, délai 30 s, puis « Fermer ». Écran éteint à l\'heure dite (après synchro) ; un toucher le rallume sans rien activer ; il s\'éteint 30 s après le dernier toucher. Cocher sur un téléphone ne le rallume pas. Hors plage il reste allumé. Sans plage : jamais éteint. Chaque centrale a ses propres réglages.'),
 test("d3","T-HMI : routine","Au début d'une routine (même pendant une plage d'extinction) l'écran s'allume sur l'onglet Routine. Cocher et décocher une étape : le téléphone suit. Aller sur un autre onglet : retour à la routine après 30 s sans toucher. Avec trois enfants ou plus, « Suite › »."),
 test("d4","T-HMI : agenda","Les événements et anniversaires des 14 prochains jours, avec la couleur des personnes, sur la principale comme sur un satellite ; ‹ › quand il y a plusieurs pages."),
 test("d5","T-HMI : courses","Cocher des articles : les lignes ne bougent pas tant qu'on reste sur l'onglet, le téléphone suit. Essayer sur un satellite (la principale doit être en 0.16.0)."),
 test("d6","T-HMI : poubelles","La veille après 18 h : carte jaune sur l'accueil et bouton « Poubelles » sur l'onglet Routine. Toucher : « Sorties », l'app suit ; retoucher dans la minute annule."),
 test("d7","T-HMI : onglet Plus","Infos réseau (boutons Code, Éteindre, Retour), Code d'appairage (absent sur un satellite), Éteindre l'écran (un toucher rallume)."),
 test("n1","Courses : groupes et vue Tout","Courses : écrire « Crémerie », « + Groupe », puis ajouter « Lait » et « Crème » dans ce groupe (menu à côté du champ). Créer un autre groupe, y mettre aussi « Crème ». Bouton « Tout » (à côté de « Par groupe ») : une seule ligne « Crème » avec les deux groupes ; la cocher coche les deux. Glisser ⠿ un article d'un groupe à l'autre ; ▲▼ sur un groupe ; ▾ pour replier."),
 test("n5","Plus de code adulte","Le code adulte n\'existe plus : les droits viennent de qui tu es (voir « Utilisateurs »). ⚙️ s\'ouvre pour tout le monde, mais un enfant ou un adulte non validé ne voit que « Moi » et « Plus »."),
 test("n2","Courses : modifier au tap","Taper sur le nom d'un article le modifie (Entrée ou taper ailleurs valide, rien ne se coche). Seul le rond à droite coche."),
 test("n3","Anniversaires","Réglages : « 🎂 Anniversaire » pour une personne, enregistrer. Agenda : « 🎂 Prénom · n ans » chaque année ; il apparaît aussi sur l'accueil le jour même. Le modifier se fait dans les réglages."),
 test("n4","Agenda : dates et séjours","« + Événement » : choisir le début règle la fin au même jour, le calendrier de la fin s'ouvre au bon mois. Un séjour de 4 jours seul : chaque jour montre « ↳ Titre · jour n/4 » et un trait foncé, bien distinct du fond du week-end."),
 test("u1","Utilisateurs : le premier appareil est admin","Sur une centrale sans appareil (ou après « unpair-all »), appairer un premier téléphone : ⚙️ → Moi indique « Admin de la maison ». Il prépare la liste du foyer (⚙️ → Foyer : enfants, adultes, anniversaires) puis choisit qui il est."),
 test("u2","Utilisateurs : un deuxième téléphone","Appairer un autre téléphone : l\'écran « Qui es-tu ? » propose les adultes et les enfants. Après le choix : « En attente de validation ». Sur le téléphone admin, la bannière « Un appareil attend ta validation » → Voir → Valider. Le deuxième téléphone passe à « Adulte » ou « Enfant »."),
 test("u3","Utilisateurs : droits","Un enfant ou un adulte non validé : pas d\'onglets Foyer, Appareils, Routines ; contacts, lieux et bacs refusent la modification (« Réservé aux adultes validés »). Les courses, l\'agenda et les coches restent libres."),
 test("u4","Utilisateurs : plusieurs appareils, plusieurs admins","Un même prénom sur deux téléphones : les deux sont dans ⚙️ → Appareils. L\'admin peut « Nommer admin » un appareil validé, ou « Retirer admin » (il en reste toujours un)."),
 test("r1","Routine : pas de compte à rebours","Ni compte à rebours ni minuteur chiffré : un message calme et une barre qui se vide. Chaussures/manteau (matin) et histoire (soir) : ⚙️ → Routines → cocher « dernière ligne droite » ; ils n'apparaissent qu'au dernier moment, avant l'heure cible."),
 test("r2","Montre : plus de minuteur chiffré","Reflasher la montre. L'étape en cours montre une barre qui se vide (pas de « 4:32 »), l'écran indique « Départ à 8 h 10 » au lieu de « dans X min », les étapes « dernière ligne droite » n'arrivent qu'à leur heure. Couleurs de la centrale (nuit), mascotte plus grande sur un disque ; une fois l'étape commencée, « Fait : [ ] » : toucher la case pour valider. Les centrales (C6, T-HMI) gardent leur jauge « +3 min » pour l'instant."),
 test("u5","Utilisateurs : admin perdu","Sur un téléphone quelconque : ⚙️ → Moi → « Téléphone d\'admin perdu ? » : appuyer sur BOOT à la centrale. Ce téléphone devient admin."),
 test("pa1","Appairer avec le bouton","Appli : ⚙️ → Synchronisation, nom de l\'appareil, code vide, « Connecter ». La centrale affiche le code et « ou appuie sur BOOT » ; un appui court sur BOOT : l\'appli se déclare appairée sans rien saisir."),
 test("pa2","Appairer avec le code","Même chose, mais en saisissant le code affiché sur la centrale (écran d\'infos ou d\'appairage) puis « Connecter »."),
 test("pa3","Liste des appareils","⚙️ → Appareils (adulte) : chaque appareil avec la personne, son rôle (Admin, Adulte, Enfant, En attente de validation) et « vu il y a … »."),
 test("pa4","Déconnecter un appareil","Sur un téléphone, déconnecter l\'autre : à sa synchro suivante, il indique qu\'il n\'est plus appairé. Il se réappaire par bouton ou par code ; les autres ne sont pas touchés."),
 test("pa5","La montre","Saisir le code de la centrale sur la montre : elle se synchronise, puis la liste de l\'appli la montre comme « Montre » (sans personne : la montre n\'a pas de droits d\'adulte)."),
 test("pa6","Code faux","Cinq codes faux de suite : « Trop d\'essais, attends quelques minutes ». Le bouton marche toujours."),
 do("th0","Garder la C6 allumée (et à jour)","La C6 reste la centrale principale : elle garde la carte SD, les appareils appairés et le nom <code>homeplanner.local</code>. La flasher en 0.12.0 d\'abord, sans « Erase device », avant la T-HMI."),
 do("th1","Flasher la T-HMI",f'Sur ordinateur : <a href="{O}flash/">page d\'installation</a> (menu « Centrale · LilyGo T-HMI »), avec une microSD en FAT32 dans la carte. Aucun port : tenir BOOT en branchant.'),
 test("th2","T-HMI : l\'image","Texte à l\'endroit, en paysage, rien de coupé ; renard et lapin aux bonnes couleurs, fond crème le jour. Sinon, une photo."),
 do("on1","Flasher l\'ONX3248G035 (0.19.1)",f'Sur ordinateur : <a href="{O}flash/">page d\'installation</a> (menu « Centrale · Open Nextion ONX3248G035 »), avec une microSD en FAT32. Aucun port : tenir BOOT, appuyer une fois sur RESET, relâcher BOOT. Première fois : cocher « Erase device ».'),
 test("on2","ONX3248G035 : l\'image","L\'interface occupe tout l\'écran 480×320 (plus de bordure noire) ; texte plus gros qu\'en 320×240, sans coupure ; image à l\'envers pour l\'instant (choisi, un réglage d\'orientation viendra) ; couleurs justes, couleurs justes (fond crème le jour, ni rouge et bleu échangés ni inversion). Une photo de l\'accueil, de la routine et des courses."),
 test("on3","ONX3248G035 : le toucher","Page d\'infos (Plus → Infos réseau) : toucher un coin de la vue, le point marqué doit tomber sous le doigt. Terminal série : <code>[TOUCH] CST826 id=…</code> au démarrage, puis <code>[TOUCH] x= y=</code> à chaque toucher. Point décalé, inversé ou échangé : noter ce que le terminal affiche en touchant les quatre coins."),
 test("on4","ONX3248G035 : tableau de bord et rôle","Mêmes essais que la T-HMI (onglets, routine, courses, agenda), en principale puis en satellite (appairage, ou BOOT 10 s) : le rôle n\'est pas lié à la carte."),
 test("rt1","Centrales tactiles : l\'accueil pendant une routine","Quand une routine commence, l\'écran revient à l\'accueil : la mascotte prend la pose de l\'étape, une carte montre l\'enfant, l\'étape en cours et un gros bouton « Fait ! » qui la valide (la suivante apparaît, la pose change). Avec plusieurs enfants, « Tous les enfants › » ouvre la liste (onglet Routine, toujours cochable)."),
 test("on5","ONX3248G035 : écran retourné","⚙️ → Appareils → sous la centrale, « Écran : extinction » → cocher « Écran retourné (rotation de 180°) », fermer les réglages pour synchroniser. À la synchro suivante l\'écran se retourne et le toucher suit (essayer chaque onglet et cocher une case). Décocher : retour à l\'endroit. Les autres cartes ne montrent pas cette case."),
 test("on6","ONX3248G035 : capteur BMP/BME","Brancher le capteur sur le bus I2C (SDA 8, SCL 7, 3,3 V ; adresse 0x76 ou 0x77) puis redémarrer la centrale : le moniteur série affiche « [ENV] BME680 found » (ou BMP180, BMP280, BME280). Sur l\'accueil, « Maison » remplace « Demain » avec température et humidité (un BMP n\'a pas d\'humidité) ; l\'onglet Météo ajoute la pression. Comparer la température à un thermomètre. Débrancher le capteur : après trois mesures ratées la ligne disparaît."),
 test("ap1","Point d\'accès : ouvert puis protégé","Centrale neuve (ou BOOT 5 s) : le réseau <code>HomePlanner-XXXX</code> est ouvert et l\'écran d\'infos affiche « Réseau ouvert ». Enregistrer un Wi-Fi puis le couper : le point d\'accès demande <code>homeplan1</code>, affiché à l\'écran. Dans le portail, « Changer le mot de passe » (8 caractères au moins) : l\'écran ne l\'affiche plus."),
 test("th7","Portail Wi-Fi : liste des réseaux","Se connecter à <code>HomePlanner-XXXX</code> (réseau ouvert à la première configuration ; ensuite le mot de passe est affiché sur l\'écran d\'infos), ouvrir <code>192.168.4.1</code>, « Rechercher les réseaux » : la liste apparaît (2-4 s) avec 🔒 pour les réseaux protégés ; toucher un réseau remplit le nom, saisir le mot de passe, enregistrer."),
 test("th8","Moniteur série de la page d'installation",f'Sur <a href="{O}flash/">la page d\'installation</a>, en bas : « Ouvrir le moniteur série », choisir le port, appuyer sur RESET de l\'appareil : les messages de démarrage s\'affichent (Copier pour me les envoyer). Fermer avant de flasher.'),
 test("th9","Liste des centrales",f'⚙️ → Appareils : une ligne « 🖥️ Centrale principale » (carte · version · adresse) puis une ligne par satellite (« 🖥️ Cuisine · Centrale · lilygo-t-hmi · v0.12.1 · 192.168.1.42 · vu à l\'instant »). Débrancher le satellite plus de 24 h : la ligne passe en orange avec « ⚠️ ». Après 2 semaines sans lecture, la principale le retire d\'elle-même (il redemandera à rejoindre s\'il est rallumé).'),
 test("th12","Droits d'un satellite","Depuis un satellite, seuls les cases des routines, les poubelles « sorties » et les courses cochées passent ; tout autre changement (réglages, contacts...) est refusé par la principale (403 / forbidden)."),
 test("th13","Mise à jour sans câble",f'Après la 0.14.0 (flashée une dernière fois en USB) : publier une version plus récente, puis ⚙️ → Appareils sur le téléphone admin : sous « Centrale principale » et sous chaque satellite, un bouton « Mettre à jour → x.y.z ». Le toucher : confirmer, « Téléchargement… », « Envoi… », « Redémarrage… » puis « est à jour ». Essayer aussi avec un téléphone non admin : pas de bouton. Si ça échoue, la centrale garde sa version (reflasher par USB sinon).'),
 test("th14","Remplacer la principale par une autre centrale",'Éteindre la C6 (principale). Sortir sa carte SD. Sur la T-HMI (satellite) : insérer cette carte, maintenir BOOT 10 s puis relâcher : « Principale… Redémarrage… ». Au retour elle affiche les routines de la maison et le nom <code>homeplanner.local</code> ; les téléphones et la montre se synchronisent sans réappairage. (Même chose avec une centrale neuve et la carte de l\'ancienne : elle reprend les appareils au premier démarrage.)'),
 test("th15","Satellite avec carte SD : copie du journal",'Insérer une carte SD (vide, formatée FAT32) dans la T-HMI satellite et la redémarrer : « [REPLICA] SD found ». Modifier une liste dans l\'app : dans la minute, « [REPLICA] generation N, sequence S » sur la série du satellite. Éteindre la C6, mettre la carte de la T-HMI dans une centrale, promouvoir (BOOT 10 s) : elle retrouve les listes, routines et appareils.'),
 test("th4","T-HMI : rejoindre la C6","Après le Wi-Fi de la T-HMI (réseau <code>HomePlanner-XXXX</code>), elle affiche « Recherche d\'une centrale… » puis « Je rejoins la maison ». Appuyer court sur BOOT de la C6 (ou ⚙️ → Appareils → « Valider » sur le téléphone admin). La T-HMI redémarre et son écran d\'infos dit « Satellite : relié » avec l\'adresse de la C6 ; puis elle montre les routines comme la C6 (jusqu\'à ~15 s)."),
 test("th5","T-HMI : suit la C6","Cocher une étape sur un téléphone ou sur la montre : elle change sur la C6 puis sur la T-HMI en ~20 s. La T-HMI n\'a pas besoin de carte SD ; téléphones et montre restent sur <code>homeplanner.local</code> (rien à réappairer)."),
 test("th6","Retirer un satellite","⚙️ → Appareils → « 🖥️ … » → Déconnecter : la T-HMI redémarre et redemande à rejoindre. Sans réponse pendant 10 min, elle reste seule (principale)."),
 test("th5","T-HMI : Wi-Fi, microSD, synchro","Configurer le Wi-Fi comme pour la C6 (partie 2), page d\'infos : Carte SD et Journal OK. Appairer un téléphone avec le nouveau code et noter si ses données arrivent sur cette centrale."),
 test("th6","La C6 après mise à jour","Facultatif : reflasher la C6 sans « Erase device », T-HMI débranchée. Nouveaux écrans, données et réglages conservés."),
 test("k1","Centrale : couleurs de jour","Fond crème, textes lisses avec accents, oreilles du renard bien visibles. L\'heure te convient."),
 test("k2","Centrale : le soir","Après 20 h : bleu nuit, écran moins lumineux. Retour au clair après 7 h."),
 test("k3","C6 : veille","Hors routine, sans y toucher ni rien cocher : l\'écran s\'éteint au bout de 15 min, même avec l\'appli ouverte. Un appui le rallume ; cocher ou ajouter un article sur un téléphone aussi."),
 test("k4","Centrale : routine","L\'écran reste allumé d\'une heure avant l\'échéance à 15 min après."),
 do("v0","Reflasher la montre",f'<a href="{O}flash/">Page d\'installation</a> (menu « Montre »), même version qu\'avant (V1, V2 ou V3), « Erase device » décochée : les réglages restent.'),
 test("v1","L\'écran « maintenant » est lisible","Sans faire défiler : avance ou retard, étape, message calme (« Plein de temps »), mascotte, bouton ; l\'heure en bas."),
 test("v2","Le petit s\'en sert seul","« C\'est parti » puis « Fait ✓ » à chaque étape. Il comprend s\'il est en avance ou en retard. Un double appui ne valide qu\'une étape."),
 test("v3","La montre reste sur Home","Laisser l\'écran s\'éteindre, rallumer : Home est toujours là, sur l\'écran principal. Après avoir quitté Home, l\'extinction ramène au cadran comme avant."),
 test("v4","Synchro au réveil","Cocher une étape sur le téléphone, attendre plus d\'une minute, réveiller la montre : l\'étape suit après quelques secondes."),
 test("v5","Liste et fin","Glisser vers le haut : toutes les étapes, routine, « Synchroniser ». Tout coché : renard et lapin fêtent ça."),
 test("v6","Batterie","Noter l\'autonomie sur une journée avec Home restée ouverte (le Wi-Fi s\'allume au réveil)."),
 test("a1","Couleurs et adultes","Réglages : choisir une couleur par enfant, ajouter les adultes avec la leur."),
 test("a2","Ajouter des événements","Agenda, « + Événement » : un rendez-vous avec une heure, des vacances sur plusieurs jours, un « à confirmer », un anniversaire qui revient chaque année. Le fond prend la couleur des personnes."),
 test("a3","Mois, semaine, jour","Dans le mois : une ligne par jour, les périodes en trait vertical, les jours fériés. Toucher un numéro ouvre le jour, toucher une ligne ajoute un événement, toucher un événement le modifie."),
 test("a4","Les 48 prochaines heures","L'accueil liste les événements proches ; un rendez-vous passé disparaît une heure après."),
 test("a5","Partage de l'agenda","Un événement ajouté, modifié puis supprimé sur un téléphone suit sur l'autre (centrale allumée)."),
 test("p1","Mode paysage","Rotation automatique activée, tourner le téléphone : onglets sur le côté, accueil et routine en deux colonnes, agenda sur deux ou trois mois. Vérifier aussi la saisie d'un événement avec le clavier ouvert."),
 test("z1","La centrale est à l'heure","Même heure que le téléphone, une minute au plus après le démarrage."),
 test("i1","Nouvelle icône","Le renard et le lapin devant la maison apparaissent dans l'onglet, puis sur l'écran d'accueil du téléphone (Android peut mettre un jour ou deux ; sinon réinstaller, après un export dans « Sauvegarde »)."),
 test("h1","Page d'accueil","Hors routine, l'application s'ouvre sur « Accueil » : heure, mascotte, événements, météo, courses, prochaine routine. Le soir après la routine, la mascotte annonce la nuit."),
 test("h2","La routine arrive toute seule","Une heure avant l'échéance, l'application passe sur la routine ; 15 min après, retour à l'accueil. Aller à la main sur un autre onglet n'est pas contrarié."),
 test("h3","Commencer en avance","Depuis l'accueil, onglet Routine, cocher une case : à la réouverture (après 5 min), c'est la routine qui s'affiche."),
 test("e1","Écran de veille","Renard ou lapin et heure à l'heure française, une minute après le démarrage au plus (il faut Internet)."),
 test("e2","Bouton BOOT","Appui court : page d'infos, qui s'efface après 30 s. Maintenir 2 s : écran éteint ; un appui le rallume. Ne pas aller jusqu'à 5 s (efface le Wi-Fi)."),
 test("e3","Appairer à la demande","Dans l'appli, vider le code et toucher « Connecter » : le code s'affiche sur la centrale pendant 60 s. L'écran revient à la veille une fois l'appairage fait."),
 test("e4","Météo sur la centrale","Avec une ville choisie dans l'appli et synchronisée : l'icône du jour et les températures apparaissent 5 s toutes les 25 s."),
 test("e5","Routine en cours","D'une heure avant l'échéance, ou dès la première case cochée : prénom, mascotte, jauge. Cocher sur le téléphone : la centrale suit en quelques secondes."),
 test("e6","Retard et fin","En retard, la jauge passe à gauche et la mascotte réconforte. Tout coché : « FINI ». 15 min après l'échéance, retour à la veille."),
 test("s1","Exporter","⚙️ → Sauvegarde → Exporter : un fichier <code>home-sauvegarde-….json</code> arrive dans les téléchargements. Il contient les contacts en clair : ne le partage pas."),
 test("s2","Restaurer","Après l'export, changer un prénom et supprimer un article. ⚙️ → Importer… → choisir le fichier → confirmer. Le prénom et l'article reviennent, aussi sur les autres téléphones reliés. Ce qui a été ajouté depuis reste."),
 test("s3","Sur un téléphone neuf","D'abord le relier à la centrale, puis importer seulement si quelque chose manque. Les codes adultes ne sont pas dans le fichier."),
])
sec("materiel","0 · Ce qu'il te faut","Tu peux t'arrêter après n'importe quelle partie : chacune marche sans les suivantes.",[
 do("m1","Un téléphone Android avec Chrome","Suffit pour la partie 1."),
 do("m2","La carte Waveshare ESP32-C6-LCD-1.47, une microSD en FAT32, un câble USB-C de données, un ordinateur avec Chrome ou Edge","Pour la partie 2."),
 do("m3","La T-Watch 2020, un ordinateur avec Python et git","Pour la partie 4. Facultatif."),
])
sec("tel","1 · Essayer sur un téléphone (sans centrale)",f'Ouvre <a href="{O}">{O}</a> sur le téléphone. Pour un premier essai, utilise des données fictives.',[
 do("t1","Installer l'application","Menu ⋮ de Chrome → « Installer l'application » (ou « Ajouter à l'écran d'accueil »)."),
 test("t4","Météo : choisir la ville","Onglet Météo → « Changer de ville ». Le conseil d'habillage apparaît aussi sur l'Accueil et la Routine. La position de la ville, arrondie à environ 1 km, est envoyée à Open-Meteo."),
 test("t8","Courses : ajouter, cocher, retirer, modifier (taper sur le nom), réordonner (⠿), groupes (rayon ou plat) et vue « Tout »"),
 test("b4","Poubelles : les dates","En bas de l'accueil, « Poubelles : dates et réglages ». Attendu : tri un jeudi sur deux (10 et 24 décembre), ordures ménagères chaque mardi. Corrige avec « Régler les jours de ramassage »."),
 test("b5","Poubelles : le rappel","Rien en temps normal. La veille à partir de 18 h un bandeau apparaît, jusqu'au jour même 16 h. « C'est sorti ✓ » le fait disparaître, aussi sur les autres téléphones. Coché par erreur : page des dates, ✏️, « Finalement pas sortie »."),
 test("b3","Poubelles : ajuster une date","✏️ → déplacer, annuler un ramassage ou revenir à la date calculée. Les semaines avec jour férié sont décalées d'un jour et marquées « à vérifier » : compare avec le calendrier de ta mairie (décalage désactivable dans les réglages des jours)."),
 test("t10","Mode avion","Ferme puis rouvre l'application : routines, courses et contacts restent là. Le fond de carte a besoin d'Internet, même si des zones déjà vues restent parfois en mémoire."),
])
sec("central","2 · La centrale ESP32-C6","À faire sur ordinateur.",[
 do("c1","Insérer la microSD et brancher la carte en USB","La microSD n'est jamais formatée par le firmware ; il y crée le dossier <code>home</code>."),
 do("c2","Flasher depuis le navigateur",f'<a href="{O}flash/">{O}flash/</a> → menu « Centrale · Waveshare ESP32-C6 » → « Installer le firmware » → choisir le port. Première installation : tu peux cocher « Erase device ». Mises à jour suivantes : <b>ne pas cocher</b>. Aucun port : débrancher, tenir BOOT, rebrancher. Sous Linux, ton utilisateur doit avoir accès au port série (groupe <code>dialout</code> ou <code>uucp</code>).'),
 do("c3","Donner le Wi-Fi à la centrale","Avec un téléphone, rejoindre le réseau <code>HomePlanner-XXXX</code> (ouvert tant qu\'aucun Wi-Fi n\'est enregistré ; sinon le mot de passe, <code>homeplan1</code> par défaut, est affiché sur l\'écran d\'infos de la centrale ; rester connecté même sans Internet), ouvrir <code>http://192.168.4.1/</code>, saisir ton Wi-Fi (2,4 GHz)."),
 test("c4","Lire l'écran de la centrale","Appui court sur BOOT. Attendu : WI-FI CONNECTE, une adresse IP, CARTE SD : OK, JOURNAL : OK et un code d'appairage."),
 test("c5","Page de santé","Sur le même Wi-Fi, ouvrir <code>http://homeplanner.local/api/v1/health</code> : <code>journal_healthy</code> vaut <code>true</code>. Si le nom ne répond pas, essaie avec l'adresse IP affichée sur la centrale (VPN coupé, pas de réseau invité)."),
 do("c6","Seulement si homeplanner.local ne répond pas : réserver l'IP dans ta box","Et utiliser cette adresse à la place du nom."),
 test("c7","Compactage du journal (firmware 0.5.0)",f'Déjà mergé : flasher depuis la page flash, sans « Erase device ». '
 "Après la partie 3, avec quelques données : dans la console série (page flash → « Logs & Console », ou tout moniteur à 115200), envoyer <code>compact</code>. Attendu : « compacted to gen 1 ». Débrancher, rebrancher : les données sont là et la page de santé indique <code>journal_generation</code> 1. Ensuite c'est automatique. Ne pas revenir au firmware 0.4.0 après un compactage."),
])
sec("lier","3 · Relier les téléphones","Le premier téléphone relié à une centrale vierge fixe les réglages de la maison : commence par celui que tu as préparé.",[
 do("l1","Relier le premier téléphone","⚙️ → « Synchronisation avec la maison » → adresse <code>http://homeplanner.local</code> (ou l'IP), un nom pour ce téléphone, puis le code affiché par la centrale (ou rien et un appui sur BOOT) → « Connecter ». Chrome demande l'accès au réseau local : <b>accepter</b>. Puis fermer les réglages."),
 test("l2","Message « Synchronisé avec la maison »"),
 do("l3","Relier un deuxième téléphone","Même chose. Il reprend les réglages de la maison ; les courses, lieux et contacts des deux sont réunis."),
 test("l4","Une coche passe d'un téléphone à l'autre","Compter jusqu'à 20 secondes, application ouverte."),
 test("l5","Courses, lieux et contacts passent aussi"),
 test("l6","Hors ligne puis retour","Couper le Wi-Fi d'un téléphone, cocher et ajouter un article, rallumer : tout se retrouve sur l'autre."),
 test("l7","Redémarrer la centrale","La débrancher puis rebrancher : les données sont toujours là."),
])
sec("montre","4 · La T-Watch (facultatif)","L'application s'ajoute à ton fork <code>T-Watch-2020</code>, qui reste intact. Prends l'environnement qui correspond à ta montre (son README indique <code>t-watch2020-v2</code> ; sinon v1 ou v3).",[
 do("wb","Sauvegarder la montre, avant le premier flash",code("pip install esptool","python -m esptool --port <PORT> --baud 921600 read_flash 0 0x1000000 sauvegarde-twatch.bin")),
 do("w0","Flasher depuis le navigateur (ordinateur)",f'<a href="{O}flash/">Page d\'installation</a> : menu « Montre », choisir V1, V2 ou V3, laisser « Erase device » décochée. Si ça marche, saute <i>Préparer et compiler</i> et <i>Envoyer</i> (coche-les).'),
 do("w1","Sinon, en ligne de commande : préparer et compiler",code("pip install platformio","git clone https://github.com/lstux/T-Watch-2020.git","git clone https://github.com/lstux/HomePlanner.git","HomePlanner/platform/twatch/install.sh T-Watch-2020","cd T-Watch-2020","pio run -e t-watch2020-v2")),
 do("w2","Envoyer sur la montre",code("pio run -e t-watch2020-v2 -t upload")+"Ne lance pas <code>uploadfs</code> : il effacerait les réglages de la montre."),
 do("w3","Wi-Fi et heure","Dans les réglages de la montre : ton réseau, puis synchronisation de l'heure et bon fuseau."),
 do("w4","Régler l'app « home »","Roue dentée → <code>http://homeplanner.local</code> (ou l'IP) et le code affiché par la centrale → flèche retour. Au premier envoi, la montre l'échange contre son propre jeton."),
 test("w5","La routine du jour s'affiche, avec renard ou lapin et accents lisibles"),
 test("w6","Cocher sur la montre → visible sur le téléphone, et l'inverse"),
 test("w7","Autonomie et écran éteint","Rouvrir l'app après une mise en veille : les coches sont là."),
 test("w8","Minuteur et jauge sur la montre","Dans la liste sous l'écran principal : un appui long sur une étape la choisit (flèche »), un appui court la coche. Vérifie qu'elle défile sans cocher par erreur."),
])

def render_item(it):
    kind,i,t,d=it
    tag='<span class="tag">test</span> ' if kind=="test" else ""
    pb=f'<button type="button" class="pb" data-id="{i}" aria-pressed="false">⚠️ Un souci</button><textarea data-note="{i}" rows="2" placeholder="Qu\'as-tu vu ?" aria-label="Description du souci" hidden></textarea>'
    return f'<li data-item="{i}"><label><input type="checkbox" id="{i}"><span>{tag}<b>{t}</b></span></label><div class="d">{d}</div>{pb}</li>'

nav="".join(f'<a href="#{a}">{t.split(" · ")[0]} · {t.split(" · ")[1].split(" (")[0]}</a>' for a,t,_,_ in S)+'<a href="#depannage">Dépannage</a>'
body="".join(f'<section id="{a}"><h2>{t}</h2><p>{intro}</p><ol>{"".join(map(render_item,items))}</ol></section>' for a,t,intro,items in S)
trouble=[
 ("homeplanner.local ne répond pas","Même Wi-Fi, VPN coupé. Certains téléphones ne résolvent pas ces noms : utiliser l'adresse IP et la réserver dans la box."),
 ("La recherche d'adresse ne trouve rien","Ajouter la ville dans la saisie. Sinon placer le lieu à la main : ➕ Lieu puis toucher la carte."),
 ("L'application garde l'ancienne version","La fermer complètement et la rouvrir deux fois avec Internet."),
 ("« Centrale injoignable »","Même Wi-Fi (pas le réseau invité), adresse IP exacte avec <code>http://</code>. Dans Chrome : réglages du site → autoriser l'accès au réseau local."),
 ("« Code d'appairage refusé »","Recopier le code affiché sur la centrale (appui court sur BOOT)."),
 ("« Firmware de la centrale à mettre à jour »","Reflasher depuis la page flash, sans cocher « Erase device »."),
 ("La centrale reste sur « WI-FI A CONFIGURER »","Wi-Fi introuvable ou mot de passe faux. Tenir BOOT 5 s efface le Wi-Fi."),
 ("JOURNAL: UNAVAILABLE","microSD absente ou pas en FAT32. Ne rien formater sans avoir sauvegardé son contenu."),
 ("La montre dit « Mets la montre à l'heure »","Wi-Fi puis synchronisation de l'heure dans ses réglages."),
]
limits=["La centrale et la montre n'ont pas encore été essayées en vrai, ni la réponse réelle des services de l'IGN : seulement compilation, tests automatiques et navigateur simulé.",
 "Le rappel des poubelles se voit en ouvrant l'application : pas de notification quand elle est fermée, et pas encore sur la montre.",
 "Les échanges avec la centrale ne sont pas chiffrés (HTTP) et les contacts sont stockés en clair : réseau domestique de confiance seulement, jamais exposé sur Internet.",
 "Le mode adulte arrête un enfant, pas quelqu'un de motivé.",
 "Le compactage du journal de la microSD (firmware 0.5.0) n'a été testé qu'en simulation, coupures de courant comprises : à éprouver sur la vraie carte avant de s'y fier tous les jours.",
 "La position des proches est saisie à la main. Rien n'est suivi."]
# Points ouverts : à tenir à jour (retirer ce qui est réglé, ajouter ce qui apparaît).
pending=[
 "Messagerie du foyer (0.32.0, ADR-011) : jamais essayée en vrai (tests sur PC seulement). À vérifier : envoi et réception entre deux téléphones, hors connexion puis reprise, à travers le relais, purge à 30 jours sur la vraie carte. Sur la Waveshare C6 aussi : pour la place, ses titres (« Appairage », « HomePlanner ») passent à la police moyenne ; vérifier qu\'ils restent lisibles et que la C6 tient (mémoire vive pendant une lecture de messages). Pas encore : notifications, conversations entre foyers, écrans des centrales ; ensuite Meshtastic (pistes : canal relié au Foyer, positions sur la carte, capteurs).",
 "LilyGo T5 4,7″ e-paper (0.34.0) : mise à jour sans câble et météo en échec, redémarrages spontanés (0.33) : mémoire interne soupçonnée, le pilote de l\'écran n\'est plus allumé que pendant un rafraîchissement (lignes « [MEM] » sur la série) ; batterie affichée sous la date. À vérifier d\'abord : météo, mise à jour depuis l\'app, plus de redémarrage. Avant (0.30.1) : premier essai sur la carte en 0.30.0, redémarrage en boucle (IO0, ligne STR de l\'écran, lu comme BOOT tenu) et écran muet (table epdiy de 1 Ko au lieu de 64 Ko) : corrigé en 0.30.1, sans nouvel essai. À vérifier : le temps de rafraîchissement, les images rémanentes (effacement complet toutes les 60 mises à jour), le contraste (0.31.0 : texte tout en noir, cartes cerclées de noir, gris plus foncés en gamma 2,2 pour les mascottes, et le fond enfin blanc pur : il sortait gris très clair ; à revoir sur l\'écran), le sens de l\'écran, les boutons (IO39, IO34, IO35 : entrées sans résistance interne), la partition FAT qui sert de carte SD. Le panneau tactile n\'est que détecté (série « [TOUCH] »), pas lu. Mises en page en 960×540 (accueil qui montre tout, agenda sur deux colonnes, météo sur une page, routine à trois enfants, listes à trois colonnes) : à juger sur l\'écran réel ; les écrans d\'infos et d\'appairage restent ceux du paysage agrandis.",
 "Accès hors de la maison (relais, dossier server/) : service, paquets (tar.gz, deb, rpm), client de la centrale (0.28.0, T-HMI, ONX et maintenant C6) et réglage/repli dans la WebApp existent, mais rien n\'a été essayé en vrai (ton serveur nginx, une vraie centrale, un téléphone en 4G). Le secret du foyer est gardé en clair dans la mémoire de la centrale, comme ses autres clés. Partage entre foyers (agenda, cartes postales) : à concevoir, après un essai avec les centrales des parents et de la sœur.",
 "Onglets des centrales : l\'onglet « À faire » ne permet pas d\'ajouter ni de supprimer une tâche (depuis l\'appli seulement). Fond qui suit l\'heure et le ciel : couleurs à juger sur l\'écran réel (le fond est uni, sans dégradé).",
 "Météo détaillée des centrales tactiles : même requête Open-Meteo qu\'avant (une par heure) ; à juger sur l\'écran réel (lisibilité du 320x240). Pas de détail au toucher, pas de carte du vent ni de vue horaire de la pluie.",
 "Point d\'accès : tester sur une centrale neuve (réseau ouvert, écran d\'infos), puis avec un Wi-Fi enregistré (mot de passe affiché), puis changer le mot de passe dans le portail (il disparaît de l\'écran) ; BOOT 5 s efface le Wi-Fi et remet le défaut. Pas encore : QR code Wi-Fi, mot de passe par appareil.",
 "Capteur d\'ambiance (BMP180/280, BME280/680) : seule l\'ONX3248G035 le lit pour l\'instant (bus I2C déjà utilisé par le toucher) ; la T-HMI et la C6 n\'ont pas de broches définies. Mesures affichées sur la centrale seulement : rien n\'est envoyé aux téléphones. Le gaz du BME680 (qualité de l\'air) n\'est pas lu. Les formules BME280 (humidité) et BME680 ne sont vérifiées que par des valeurs de régression : à comparer à un thermomètre.",
 "Rotation à 180° : seule l\'ONX3248G035 sait retourner son écran (réglage par centrale, appliqué à la synchro) ; pour les autres cartes il faut changer <code>LCD_MADCTL</code> à la compilation.",
 "ESP32-C3 super mini + OLED 128×64 (0.33.0) : jamais essayée sur la carte (seulement compilée en CI et testée sur PC). Contrôleur d\'écran SSD1306 par défaut depuis 0.33.2 (la 0.33.1 ne savait piloter qu\'un SH1106 : écran noir sur un SSD1306). Broches par défaut = ton câblage ( écran SDA 21 / SCL 20, SD CS 10 / MOSI 9 / CLK 8 / MISO 7, boutons 0 à 3 supposés OK, retour, haut, bas : à corriger avec « pins » si l\'ordre diffère). Pas encore : capteur BMP/BME, menu aux boutons, écran retourné.",
 "Protéger la suppression d'un événement de l'agenda (droits d'adulte) ?",
 "Demandes de validation en attente : à afficher sur mobile, pour les admins seulement (pas sur les centrales ni la montre).",
 "T-HMI : ajouter un article depuis l'écran, faire défiler plus de trois étapes d'une routine, couleurs de nuit à juger sur l'écran. Bouton poubelles sur la C6 (sans toucher : à valider sur le téléphone).",
 "Panne de la principale : pas de bascule automatique (c'est à faire à la main : carte SD déplacée puis BOOT 10 s sur le satellite). Satellites : ils relisent la principale toutes les 15 s ; si elle est éteinte ils gardent les dernières données jusqu'à leur redémarrage (cache sur carte SD possible), et téléphones et montre ne passent pas par eux. Synchro directe entre centrales : pas faite.",
 "Accueil tactile : renard et hase alternent toujours (décidé) ; la pose de l\'étape suit le premier enfant seulement. Les poses des thèmes Friends et Roadtrip ne sont pas sur les centrales (thème Kids seulement).",
 "Fork T-Watch (lstux/T-Watch-2020) : fusionner la PR #23 (plantage Wi-Fi d'une montre neuve), puis reflasher la montre avec « Erase device ».",
 "ONX3248G035 : jamais essayée sur le vrai matériel (écran, toucher, microSD ; l\'orientation du toucher est déduite des exemples du fabricant). Mise en page native 480×320 pour tous les onglets (accueil 0.24.0, agenda, météo, courses, À faire et routine 0.25.0) ; seul « Plus » reste en 320×240 agrandi. RTC, pile et haut-parleur non utilisés.",
 "Consommation de la C6 avec l'écran en veille : comparer au 177 mA d'avant.",
 "Pas encore essayé sur le vrai matériel : tableau de bord de la T-HMI (0.16.0), satellites (0.12.0), liste des réseaux du portail (0.12.1), nouveaux écrans de la C6, appairage par bouton, échange de code de la montre, reprise de la carte SD.",
 "Synchro partagée entre foyers (PocketBase) : document de conception à écrire, d'abord agenda commun et anniversaires, puis messages et photos.",
 "Poses des mascottes : Kids et Friends ont leurs 6 poses (renard et hase) ; il reste 12 images à générer (Roadtrip : 2 conversations, voir docs/poses-mascottes.md), puis à me confier pour le détourage. Sans image, l'app garde les humeurs. Plus tard : un thème par personne, et d'autres personnages (Maťo, Katka, Babka Zuzana, Hugo, Lola) qui n'existent que sur les planches. Couleurs des thèmes Friends et Roadtrip à juger à l'écran.",
 "Plus tard : avatars, rappels et import de l'agenda, notifications.",
 "Mise à jour des centrales : pas encore de signature du firmware (la centrale fait confiance au site GitHub Pages en HTTPS, md5 vérifié). La C6 est à 99,4 % de son emplacement OTA (1 955 264 octets sur 1 966 080, avec le relais : il reste 10 816 octets pour 8 192 exigés) : plus de place pour de nouvelles fonctions sans en retirer. La CI affiche maintenant qui occupe la flash (tools/size_report.py) ; pistes pour regagner de la place : bundle de certificats réduit (66 Ko), code de serveur TLS inutile dans mbedtls, exceptions C++ (66 Ko d\'eh_frame), poses ; le relais sur la C6 n\'a pas été essayé sur du vrai matériel (mémoire vive). Piste : agrandir les emplacements à 0x1F0000 (+64 Ko chacun, la table des partitions n\'est écrite que par USB) ; la CI vérifie maintenant la taille réelle du .bin. Une coupure de courant juste après une mise à jour la fait revenir en arrière (et elle ne la retente pas seule la nuit).",
]
# Sessions Claude qui ont touché au projet : y ajouter la sienne (titre, lien) si elle n'y est pas.
sessions=[
 ("HomePlanner : centrale, courses, agenda","https://claude.ai/code/session_017uTLcXxC91Ezahr1MjReBT"),
 ("HomePlanner : tableau de bord de la T-HMI","https://claude.ai/code/session_017uTLcaqxgNniEaQ96pe4yQ"),
 ("HomePlanner : thèmes et poses de la WebApp","https://claude.ai/code/session_017uTLcaXCKbrkSAatF4MigN"),
]

page=f'''<!doctype html>
<html lang="fr">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Home : guide d'installation et de test</title>
<style>
:root{{--bg:#f3f6ef;--card:#fff;--ink:#243b35;--soft:#5f726a;--line:#dbe4d7;--accent:#2f6b52;--warn:#b4530a;--warnbg:#fdebdc;--code:#eaf0e6}}
@media (prefers-color-scheme:dark){{:root{{--bg:#121a17;--card:#1b2521;--ink:#e6efe9;--soft:#9db0a7;--line:#31403a;--accent:#7fd0a8;--warn:#ffb375;--warnbg:#43301f;--code:#101714}}}}
*{{box-sizing:border-box}} body{{margin:0;background:var(--bg);color:var(--ink);font:16px/1.5 system-ui,sans-serif}}
main{{max-width:720px;margin:auto;padding:16px}} h1{{font-size:26px;line-height:1.2}} h2{{font-size:20px;margin:32px 0 4px}}
a{{color:var(--accent)}} [id]{{scroll-margin-top:70px}}
.bar{{position:sticky;top:0;background:var(--bg);padding:10px 0;z-index:2;border-bottom:1px solid var(--line)}}
progress{{width:100%;height:10px;accent-color:var(--accent)}}
nav{{display:flex;flex-wrap:wrap;gap:8px;margin:12px 0}} nav a{{border:1px solid var(--line);background:var(--card);border-radius:99px;padding:6px 12px;font-size:14px;text-decoration:none}}
ol,ul.plain{{list-style:none;padding:0}} li[data-item]{{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:12px;margin:10px 0}}
li.ok{{opacity:.65}} li.bad{{border-color:var(--warn);background:var(--warnbg)}}
label{{display:flex;gap:12px;cursor:pointer}} input[type=checkbox]{{width:24px;height:24px;flex:none;accent-color:var(--accent)}}
.d{{color:var(--soft);margin:4px 0 0 36px;overflow-wrap:anywhere}} .tag{{font-size:11px;text-transform:uppercase;border:1px solid var(--accent);color:var(--accent);border-radius:6px;padding:1px 5px}}
pre{{background:var(--code);color:var(--ink);padding:10px;border-radius:8px;overflow-x:auto;font-size:13px}} code{{background:var(--code);border-radius:4px;padding:0 3px}}
button{{font:inherit;border:1px solid var(--line);background:var(--card);color:var(--ink);border-radius:10px;padding:8px 14px;cursor:pointer}}
.pb{{font-size:13px;margin:8px 0 0 36px;padding:4px 10px}} .pb[aria-pressed=true]{{border-color:var(--warn);color:var(--warn)}}
textarea{{width:100%;margin-top:8px;font:inherit;background:var(--card);color:var(--ink);border:1px solid var(--line);border-radius:8px;padding:8px}}
</style>
</head>
<body><main>
<h1>Home : installer et tester, pas à pas</h1>
<p>Coche au fur et à mesure. Si quelque chose cloche, touche « Un souci », note ce que tu vois, puis copie le rapport en bas de page et colle-le à Claude. Les coches restent dans ce navigateur.</p>
<div class="bar"><span id="count"></span><progress id="progress" max="100" value="0"></progress></div>
<nav aria-label="Parties">{nav}</nav>
{body}
<section id="depannage"><h2>Dépannage</h2><ul class="plain">{"".join(f"<li><p><b>{q}</b><br>{a}</p></li>" for q,a in trouble)}</ul></section>
<section><h2>Limites connues</h2><ul>{"".join(f"<li>{l}</li>" for l in limits)}</ul></section>
<section id="suspens"><h2>Points en suspens</h2><ul>{"".join(f"<li>{l}</li>" for l in pending)}</ul></section>
<section id="conversations"><h2>Conversations</h2><p>Sessions Claude qui ont modifié ce projet.</p><ul>{"".join(f'<li><a href="{u}">{t}</a></li>' for t,u in sessions)}</ul></section>
<section id="rapport"><h2>Mon rapport</h2><p><button type="button" id="copy">Copier le rapport</button> <span id="copied" role="status"></span></p><textarea id="report" rows="8" readonly aria-label="Rapport"></textarea></section>
</main>
<script>
(function(){{
  var KEY="home.guide.v1", state={{}};
  try{{state=JSON.parse(localStorage.getItem(KEY))||{{}}}}catch(e){{}}
  var items=[].slice.call(document.querySelectorAll("li[data-item]"));
  function get(id){{return state[id]||(state[id]={{}})}}
  function refresh(){{
    var done=0, bad=[], todo=[];
    items.forEach(function(li){{
      var id=li.dataset.item, s=get(id), title=li.querySelector("b").textContent;
      li.querySelector("input").checked=!!s.ok; li.classList.toggle("ok",!!s.ok&&!s.bad); li.classList.toggle("bad",!!s.bad);
      li.querySelector(".pb").setAttribute("aria-pressed",String(!!s.bad)); li.querySelector("textarea").hidden=!s.bad;
      if(s.ok)done++;
      if(s.bad)bad.push("- "+id+" "+title+" : "+(s.note||"(sans détail)")); else if(!s.ok)todo.push(id);
    }});
    document.getElementById("count").textContent=done+" / "+items.length+" faits"+(bad.length?" · "+bad.length+" souci(s)":"");
    document.getElementById("progress").value=100*done/items.length;
    document.getElementById("report").value="Rapport de test Home\\nFaits : "+done+"/"+items.length+"\\nSoucis :\\n"+(bad.join("\\n")||"aucun noté")+"\\nPas encore faits : "+(todo.join(", ")||"aucun");
    try{{localStorage.setItem(KEY,JSON.stringify(state))}}catch(e){{}}
  }}
  items.forEach(function(li){{
    var id=li.dataset.item, note=li.querySelector("textarea");
    note.value=get(id).note||"";
    li.querySelector("input").onchange=function(e){{get(id).ok=e.target.checked;refresh()}};
    li.querySelector(".pb").onclick=function(){{get(id).bad=!get(id).bad;refresh()}};
    note.oninput=function(){{get(id).note=note.value;refresh()}};
  }});
  document.getElementById("copy").onclick=function(){{
    var area=document.getElementById("report"), out=document.getElementById("copied");
    function manual(){{area.focus();area.select();out.textContent="Sélectionné : copie-le à la main."}}
    try{{navigator.clipboard.writeText(area.value).then(function(){{out.textContent="Copié."}},manual)}}catch(e){{manual()}}
  }};
  refresh();
}})();
</script>
</body></html>
'''
import pathlib
open(pathlib.Path(__file__).resolve().parent.parent/"web/guide/index.html","w").write(page)
print(len(page))
