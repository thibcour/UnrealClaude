# Jeu de vérification jetable — compilé sous UE 5.7.4

Le projet et le compagnon ont compilé; la carte existe dans la copie de travail
UCValidation/UE57-00046735. PIE/MCP, captures et benchmark ont des tests réels.
Le paquet Windows et les codes des scénarios restent à mesurer. UpgradeReferenceView
a ajouté un PlayerStart reproductible; l'export JSON de la carte a été régénéré
par la suite MCP Asset. Voir PASSATION_CLAUDE.md à la racine du fork.

UCFixture.CreateProjectMaterial crée une fois `/Game/Fixture/M_FixtureBase`
(paramètres Tint et Roughness), utilisé par la suite MCP Asset. Il est idempotent
et réservé à cette fixture en unattended. Le lancer avant la première suite Asset
sur une copie neuve.

Cette fixture permet de tester le compagnon sans connaître les scénarios du futur
jeu. La copier dans un dossier de travail neuf, y ajouter les deux plugins sous
Plugins, puis compiler la cible UCVerificationGameEditor avec le moteur 5.7.4.
Le projet de l'utilisateur et ses sauvegardes ne sont pas nécessaires.

Dans cette copie seulement, lancer Automation avec le préfixe exact
UCFixture.CreateReferenceMap en unattended/nullrhi. Ce test crée une
petite carte avec un cube et une lumière sous /Game/Maps/Reference. Il refuse une
carte déjà présente; utiliser une copie neuve pour le rejouer. Ouvrir ensuite cette
carte pour les tests avec rendu et le benchmark, puis la cuire avec BuildGame.ps1.

Lot 14 : UCFixture.LightReferenceMap ajoute à cette carte un sol (FixtureFloor),
un ciel (FixtureSky), une lumière de ciel (FixtureSkyLight) et nomme le soleil
FixtureSun. Il est rejouable : chaque élément est cherché par son nom avant d'être
créé. Les cartes neuves créées par CreateReferenceMap les ont déjà.

Scénarios enregistrés par le jeu : Fixture.Pass, Fixture.Fail, Fixture.Seed,
Fixture.Speed, Fixture.Timeout, Fixture.SaveRoundtrip. Le dernier teste une
sérialisation SaveGame en mémoire et ne touche pas une sauvegarde du joueur.
Seed compare le générateur contrôlé; Speed consomme SimSpeed dans une petite
simulation de fixture. Ils ne prouvent pas le déterminisme d'un autre jeu.

Résultats attendus : Pass/Seed/Speed/SaveRoundtrip code 0; Fail code 1; nom inconnu
code 2; Timeout code 124. Ces résultats restent à mesurer dans le vrai moteur et
dans un paquet Windows. Les sources présentes ne valent pas exécution réussie.
