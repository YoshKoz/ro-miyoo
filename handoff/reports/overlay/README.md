# Reproduceerbare uitrustingstest

Voer `bash replay.sh` uit vanuit deze map. De runner maakt een nieuwe map aan naast de andere bewijzen. Hij leest het lokaal beschikbare GRF met vastgelegde SHA-256, bouwt de bijgewerkte hostversie en gebruikt de 25-mapkandidaat met de afzonderlijk gegenereerde RIT2-database. Alle saves zijn speciaal voor deze test aangemaakt.

De visuele matrix bevat 16 camera-instellingen voor een novice zonder overlay, Hat, Knife, Hat met Knife, Sword en Lord Kaho's Horn. De aanvalstest vergelijkt dezelfde save en dezelfde renderstatus tegen een controlestage zonder de overlay. Hij controleert twaalf frames voor elk van acht kijkrichtingen. Met de gerepareerde renderer zijn Knife en Sword in alle acht richtingen zichtbaar tijdens de aanval. Beide originele overlays hebben lege idle-acties.

Cap is als clientpaar en geconverteerde overlay aanwezig. De pre-renewal database staat Cap voor deze novice niet toe.

De uitvoer van de geslaagde herhaling staat in `../overlay-replay-WfKnOxjl`. De bestanden met de rode en groene pixelvergelijking staan naast deze notitie. Art en saves blijven lokaal.
