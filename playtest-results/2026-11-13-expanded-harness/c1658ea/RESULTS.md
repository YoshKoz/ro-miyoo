# Historische gecombineerde hostrun vóór de laatste yaw-telemetrycorrectie

Geteste bron: `c1658ea1510d93ba7d93b8c863d7acd4d84b2ee8`.
De bestanden in deze map horen uitsluitend bij die bronversie. Zij zijn
niet hernoemd of hergebruikt als bewijs voor de latere kandidaat.

De run bevat 181 geslaagde corechecks, 50 harness-tests normaal en onder
Python `-O`, 19 boardtests en volledige GCC/Clang-synthetische integratieruns.
Elke compiler bevestigde vier render/cache-regressies, de doorlopende route
met koude herstart, acht UI-edgecases met herstarts en de vier verwachte
negatieve gameplaygevallen. De bijbehorende ruwe bestanden staan in deze map.

Dit is hostbewijs zonder echte clientassets of Miyoo-toegang. `content.log`
registreert NOT RUN wegens ontbrekende private data; het deviceplan is alleen
als dry-run gegenereerd en niet uitgevoerd.

De actuele overdrachtsmeting is
[2537e74](../2537e74/RESULTS.md), die ook de daadwerkelijk teruggelezen
renderer-yaw logt in plaats van alleen de aangevraagde starthoek. Gebruik
die latere kandidaat voor de nieuwe testopdracht.
