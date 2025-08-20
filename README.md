# Simulace tekutin - Voda unikající z přehrady
### Semestrální práce - B4M39MMA – Multimédia a počítačová animace

Cílem této semestrální práce je implementovat *real-time* simulaci tekutiny v Unreal Engine 5 a zasadit výslednou simulaci do prostředí připomínajícího průtok vody přehradou. Pro základní implementaci jsme se rozhodli jako cíl vytvořit vícevláknovou simulaci na procesoru s kvádrem omezenou doménou simulace, uvnitř které se pohybuje tekutina reagující na překážky připomínající otvor/přeliv přehrady. 

Práce úspěšně implementovala základní simulaci tekutiny na procesoru za použití variace metody *Smoothed Particle Hydrodynamics*. Pomocí optimalizovaných statických částic byla vytvořena robustní bariéra domény simulace i statické překážky připomínající malou přehradu či hráz.

![Dam scene](scene.png)

Implementace je stále velice základní a má jistě velký prostor pro zlepšení, mimo nespočet složitějších a fyzicky přesnějších technik vylepšení simulace samotné, je velký prostor pro zlepšení i ve vizualizaci tekutiny pomocí složitějších shaderů či implicitních povrchů.

Více informací lze nalézt v přiloženém reportu semestrální práce `MMA_report.pdf`