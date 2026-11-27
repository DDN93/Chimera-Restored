# G5 — Chimera Restored en jeu

Halo Custom Edition Restored · Édition portable r220 · Version du 25 novembre 2026

Ouvrez le panneau en jeu pour régler les polices, l’affichage et le HUD ou utiliser les outils de campagne. G1 présente Chimera dans son ensemble. G2 détaille la console et le mode développeur.

## 01 · Ouvrir le panneau et vérifier la version

### Accéder aux réglages

**Avant de commencer**

- Sélectionnez un profil et chargez la scène où vous souhaitez voir les changements.
- Fermez la console.

1. Appuyez sur **Ctrl+F10** dans la fenêtre de Halo.
2. Choisissez **Fonts**, **Visual**, **Cheats** ou **Maps**.
3. Survolez une commande pour afficher son aide.
4. Appuyez sur **Échap** ou **Ctrl+F10** pour refermer le panneau.

> **Résultat :** Les commandes du personnage reprennent dès que le panneau est fermé.

**Rétablir :** Avant d’enregistrer, utilisez la commande d’annulation dans Fonts ou Visual. Les valeurs Spartan Custom s’enregistrent automatiquement.

### Identifier la DLL

Lorsque `console=1` figure dans la section `[halo]`, ouvrez la console avec la touche correspondante et saisissez cette commande.

```text
chimera
```

Chimera affiche son identifiant de version. Plusieurs versions compilées peuvent utiliser le même identifiant. Pour reconnaître le fichier `strings.dll` exact, comparez son SHA-256 à la somme fournie dans le paquet Chimera.

## 02 · Polices et préréglages par langue

Si l’INI n’est pas encore initialisé, Chimera applique le préréglage au premier lancement avec une langue et un format pris en charge, puis l’enregistre comme base des réglages manuels. Les lancements suivants conservent vos modifications enregistrées.

L’initialisation automatique concerne uniquement les cartes et UI originales reconnues. Avec une carte ou UI personnalisée inconnue, les polices natives restent protégées et l’INI n’est pas initialisé automatiquement. Consultez le chapitre 09 avant d’activer le remplacement.

### Ajuster une catégorie

1. Ouvrez **Ctrl+F10 → Fonts** et choisissez une catégorie avec **<** ou **>**.
2. Passez de **Language preset** à **Edit saved INI** pour modifier les valeurs enregistrées.
3. Activez **Show text** pour mettre en évidence les textes visibles dans la catégorie.
4. Changez une valeur à la fois. **Loaded** indique la police réellement chargée.
5. Lorsque le résultat vous convient, cliquez sur **Save to INI**.

| Commande | Fonction |
| --- | --- |
| **All text** | Bascule tous les textes entre polices d’origine et polices de remplacement, en conservant les valeurs par catégorie. |
| **Category** | Applique cette bascule à la catégorie sélectionnée. |
| **Family / Match native** | Recherche une police avec aperçu ou laisse Chimera choisir un remplacement adapté à la police d’origine. |
| **Size, Width, Weight** | Taille, largeur et graisse du remplacement. **Width 0** règle la largeur automatiquement. |
| **Offset X/Y, Shadow X/Y** | Déplacent respectivement le texte et son ombre. |
| **Reset category** | Recharge les valeurs enregistrées de la catégorie sélectionnée. |
| **Apply language preset** | Applique le préréglage de la langue chargée aux six catégories et l’enregistre dans l’INI. |

> **Résultat :** L’aperçu se met à jour immédiatement. L’enregistrement conserve les valeurs dans `chimera.ini`.

**Rétablir :** Utilisez **Undo edits** avant d’enregistrer. **Load from INI** relit les valeurs en mode manuel. Faites une copie avant d’utiliser **Apply language preset**, qui remplace les six catégories.

## 03 · Champ de vision, FPS et HUD

### Régler l’affichage

1. Ouvrez **Ctrl+F10 → Affichage → Caméra et FPS**.
2. Choisissez le champ de vision automatique, celui du jeu ou une valeur manuelle entre **30 et 150 degrés**.
3. Choisissez la disposition du HUD en écran large. L’option **Désactivé** est indisponible lorsque le système de polices du HUD est actif. **Fixer FOV de l’arme** conserve le champ de vision du modèle de l’arme quand celui de la caméra change.
4. Activez le compteur de FPS et, au besoin, une limite de **30 à 1000 FPS**. Le pilote graphique et la synchronisation verticale peuvent également limiter le débit.
5. Enregistrez les réglages dans l’INI.

### Positionner le HUD

Ouvrez **Affichage → HUD**. Les marges horizontale et verticale sont de **32/24** en **Restored**, **48/36** en **OG Xbox** et **8/8** en **PC**. L’option **Manuel** permet de les régler en unités du HUD. Les repères de marge et la visibilité du HUD s’appliquent à la session.

> **Résultat :** Chimera relit les sections `[visual]` et `[hud_layout]` au prochain lancement. La résolution et la fréquence de rafraîchissement se règlent dans `[video_mode]`.

**Rétablir :** Annulez l’aperçu ou rechargez le fichier INI.

## 04 · Campagne, Spartan et boucliers

### Choisir les effets Spartan

1. Dans une campagne chargée, ouvrez **Ctrl+F10 → Cheats → Spartan**.
2. Sélectionnez **Original**, **Books** ou **Custom**. Books charge des valeurs prédéfinies. Toute modification de ces valeurs fait passer à Custom.
3. Réglez séparément les dégâts de mêlée et la poussée. Dans **Overshield settings**, définissez les effets temporaires pendant l’activation du surbouclier.
4. Fermez le panneau pour reprendre la main.

| Commande | Fonction |
| --- | --- |
| **Gentle push** | Ajoute une légère poussée au coup de mêlée. |
| **Launch on kill / Launch every hit** | Projettent la cible au coup mortel ou à chaque coup, respectivement. |
| **Melee instant kill** | Augmente fortement les dégâts de mêlée sur les cibles compatibles. Les règles et immunités du jeu continuent de s’appliquer. |
| **Melee energy shields** | Permet au joueur à pied de désactiver temporairement par des coups de mêlée les barrières énergétiques covenantes posées au sol. |

### Désactiver une barrière énergétique

**Books** active l’option. Vous pouvez la régler séparément en **Custom**. Un coup sur une barrière compatible applique **70 %** des dégâts de mêlée de l’arme équipée, puis le multiplicateur Spartan. Lors de l’essai sur `b30`, fusil à plasma équipé et barrière chargée, il a fallu **3 coups à 1×**, **2 en Books** et **1 à 3×**. La barrière se recharge. Le nombre de coups dépend de l’arme et des conditions.

> **Résultat :** Ces réglages s’appliquent en campagne. Custom enregistre ses valeurs sous `[spartan_custom]`. Le jeu démarre toujours en **Original**.

**Rétablir :** Sélectionnez **Original** pour rétablir Spartan. **Cheats OFF** décoche les options de triche. Rétablissez la caméra, l’affichage filaire et la vitesse avec leurs propres commandes. Les objets déjà générés restent sur la carte.

### Explorer une carte

**Maps** permet de charger une carte de campagne installée. Sélectionnez un profil et sauvegardez d’abord votre progression. **Camera** donne accès à la caméra libre et à l’affichage filaire. Les deux s’utilisent aussi dans une partie locale hébergée en solo. La téléportation vers la caméra est disponible en campagne.

**Game − / +** change la vitesse globale de la campagne, y compris celle du personnage. Cliquez sur la valeur centrale pour revenir à **1×**.

## 05 · Ralenti en campagne

Le ralenti réduit temporairement la vitesse de tout le jeu, joueur compris. Il s’utilise uniquement en campagne.

### Activer le ralenti et attribuer une touche

1. Ouvre **Ctrl+F10 → Cheats**. Le ralenti se trouve sous les commandes **Game**. Clique sur **Ralenti : NON** pour l’activer.
2. Clique sur **Attribuer la touche**, puis appuie sur une touche libre. Pour attribuer **Ctrl** ou **Maj**, appuie sur la touche seule puis relâche-la. **Échap** annule l’attribution. **Effacer la touche** supprime le raccourci actuel.
3. Règle les valeurs avec **−** et **+**. Les modifications sont enregistrées immédiatement dans la section `[focus]` de `chimera.ini`.

| Commande | Plage et valeur initiale |
| --- | --- |
| **Durée** | De **2,5 à 10 s** réelles à pleine charge, par pas de **0,5 s**. Valeur initiale **2,5 s**. |
| **Vitesse** | De **0,10× à 0,95×**, par pas de **0,05×**. Valeur initiale **0,75×**. |

Le facteur s’applique à la vitesse globale en cours. À **1×**, le réglage **0,50×** divise la vitesse par deux. La vitesse effective reste au moins à **0,10×**. Il faut dépasser ce seuil pour déclencher le ralenti.

### Déclencher, arrêter et recharger

Ferme le panneau, puis appuie sur la touche attribuée en jouant. Quand le HUD est visible, l’horloge et la barre bleues se trouvent sous la jauge de bouclier dans les missions d’origine. Avec un autre HUD, elles sont en bas au centre. Appuie de nouveau sur cette touche pour arrêter le ralenti et garder la charge restante. La vitesse précédente revient à l’arrêt, quand la charge est épuisée, à l’ouverture du panneau ou à la mise en pause. Quand le ralenti est inactif, une barre vide se remplit en **20 s** de jeu effectif. Modifier la durée conserve le pourcentage de charge.

Avec **Signaux : OUI**, un son marque le début et la fin du ralenti en jeu.

**Rétablir :** Clique sur **Ralenti : OUI** pour l’arrêter en conservant la touche attribuée et les réglages.

## 06 · Console et téléchargement de cartes

### Vérifier DevMode

Fonts et Visual fonctionnent avec DevMode désactivé. Vérifiez l’état avant de le modifier. Le paquet portable fournit un réglage initial.

```text
chimera_devmode
chimera_devmode 0
```

> **Résultat :** La première ligne affiche l’état actuel. La seconde désactive le mode développeur. La préférence est enregistrée dans `preferences.txt`.

**Rétablir :** Si vous avez à nouveau besoin des commandes de développement, utilisez `chimera_devmode 1`.

### Télécharger une carte manquante

Rejoignez le serveur comme d’habitude. Chimera affiche la progression dans le jeu. Si la source habituelle ne fournit pas la carte, Chimera essaie les sources alternatives et vérifie le fichier avant de l’installer. Un message signale l’échec si aucune copie valide n’est disponible.

Le paquet portable place normalement les cartes dans `My Games\Halo CE\chimera\maps`. Le paramètre `download_map_path` dans `[halo]` permet de changer de dossier. `map_fallback.log` se trouve dans le dossier de données de Chimera. Pour désactiver les sources alternatives, fermez Halo et réglez `enabled=0` dans le fichier facultatif `map_fallback.ini`, à côté du journal.

Les paramètres de repli et l’index HaloNet sont intégrés à la DLL. Les fichiers externes de configuration et d’index sont facultatifs. MAP, ZIP, RAR/RAR5 et 7z sont contrôlés avant installation ; une carte absente ou non valide est rejetée.

## 07 · Fichiers et mise à jour

| Fichier ou dossier | Contenu |
| --- | --- |
| `strings.dll` à côté de `haloce.exe` | Version compilée de Chimera pour le client. |
| `chimera.ini` | Réglages des polices, de l’affichage et de Spartan Custom. |
| `fonts` | Polices du paquet portable. |
| `My Games\Halo CE` | Emplacement habituel des profils et des sauvegardes. |
| `My Games\Halo CE\chimera\preferences.txt` | Préférences des commandes du client. |

### Mettre à jour ou revenir à la version précédente

1. Fermez Halo et sauvegardez la DLL, l’INI, les polices et les profils.
2. Comparez le SHA-256 de la nouvelle DLL avec celui du paquet Chimera.
3. Copiez la DLL à côté de l’exécutable client. Conservez votre INI et vos profils.
4. Lancez le jeu et essayez d’abord un réglage dans le panneau.

**Rétablir :** Fermez le jeu et restaurez les fichiers concernés depuis votre sauvegarde, y compris l’INI ou les polices si vous les avez modifiés. Gardez les fichiers du serveur dédié séparés.

## 08 · Notes techniques

Ce guide traite de la version testée de Chimera Restored du **25 novembre 2026** incluse dans l’édition portable r220. Les boutons affichés en anglais sont cités sous leur nom d’origine. Le README et la documentation de la DLL détaillent la compilation et les vérifications. Consultez G1–G4 pour les commandes générales de Chimera, la console et le serveur dédié.

Les textes graphiques reconnus des menus et titres originaux sont restaurés à l’exécution, halo lumineux compris, sans modifier les cartes ni les zones cliquables. Ce traitement est indépendant de vos réglages Fonts. Les images des UI personnalisées ne sont pas remplacées aveuglément. Les en-têtes client F1/F2 suivent la langue chargée et F2 adapte ses colonnes ; les messages fournis par le serveur ne sont pas traduits.

## 09 · Cartes personnalisées, UI et polices

### Charger du contenu solo installé

Ouvrez **Ctrl+F10 → Maps**. Choisissez **Campaigns**, **Firefight** ou **Other levels**, cliquez sur **Refresh**, sélectionnez un groupe et une mission, puis confirmez **Load selected**. Choisissez d’abord un profil ; le chargement peut perdre la progression non enregistrée. Aucun code de triche n’est activé automatiquement.

Le navigateur cherche les cartes solo valides dans le dossier principal et le dossier de téléchargement configuré. Il exclut multijoueur, UI et ressources. Les cartes solo non classées apparaissent dans **Other levels**. Un fichier local facultatif `custom_content.json`, à côté de `chimera.ini`, peut définir des groupes campagne ou Firefight et un ordre explicite. Les missions absentes sont indisponibles. Le nom seul ne permet pas d’identifier Firefight ; le navigateur ne télécharge pas de campagnes.

Les transitions restent gérées par les scripts de l’auteur. Aucune fin universelle ni mission suivante n’est devinée. Utilisez le sélecteur si le mod impose un chargement manuel. Les ressources doivent correspondre à l’édition Shared ou English Individual. Chimera ne supprime pas les exigences OpenSauce/YELO ou SPV3.

### Polices personnalisées et Universal UI facultative

Le contenu inconnu conserve les polices natives. **Maps → Custom fonts → Override ON** autorise leur remplacement pour la carte actuelle avec les valeurs manuelles INI. Un changement de carte réinitialise l’autorisation. **Match native** exige toujours une police reconnue. Sinon, désactivez Match et choisissez Family manuellement. Vos préréglages enregistrés sont conservés.

Seule English Individual inclut **Universal UI 1.1** inactive dans `Optional Add-ons`. Son PDF anglais explique la sauvegarde et l’installation manuelle de `maps/ui.map`. L’UI originale reste active par défaut. Boutons et mentions « Coming Soon » restent ceux de 2014 ; les liens actualisés ne les modifient pas. Utilisez **Maps** pour les cartes compatibles ultérieures. Aucune mission personnalisée n’est fournie.

## 10 · Copie facultative de Chimera officiel

Chimera Restored reste actif par défaut. La **DLL officielle Chimera 1.0.0r1326 non modifiée** (1er novembre 2026) est fournie avec sa licence et son README originaux, pour comparaison ou comme alternative. Le ZIP contient uniquement ces trois fichiers, sans INI par défaut ni polices. Il ne s’active pas automatiquement.

L’archive se trouve dans `Optional Add-ons\Chimera Official` :

`Chimera 1.0.0r1326 - Official Backup.zip`

1. Fermez Halo. Sauvegardez la `strings.dll` Restored active et votre `chimera.ini` dans un dossier distinct.
2. Extrayez le ZIP ailleurs. Copiez uniquement sa `strings.dll` près du client `haloce.exe` ; conservez les polices existantes.
3. Conservez INI, `fonts`, `My Games`, réseau, DXVK et Dedicated Server. Ne les écrasez pas avec les valeurs officielles par défaut.
4. Lancez Halo et vérifiez la version avec `chimera` dans la console. Le panneau Restored Ctrl+F10 n’est plus disponible.

Chimera officiel garde ses fonctions standard, mais pas les panneaux Restored, préréglages/Match, restauration des textes graphiques, corrections géométriques, protection des polices personnalisées, navigateur Maps, effets Spartan/boucliers, ralenti ou téléchargeur multiserveur amélioré. Il lit famille, taille, graisse, décalages et ombres standard ; Width, Match et réglages du panneau Restored sont ignorés. Le rendu peut différer ; la compatibilité cartes/UI n’est pas garantie.

**Revenir à Restored :** Fermez Halo et restaurez la DLL Restored sauvegardée. Restaurez aussi son INI correspondant si vous l’avez modifié. Cartes et profils n’ont pas à être remplacés.
