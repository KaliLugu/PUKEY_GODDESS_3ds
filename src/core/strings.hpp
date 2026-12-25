#pragma once
#include <initializer_list>
#include <string>

// Everything the port itself displays, in each supported language. The game's own texts come from
// the player's copy (data/text_<code>.txt).

enum class Language { English, French, Spanish };
constexpr int kLanguageCount = 3;

// {0}, {1}... are replaced by the arguments of tr(). Every language must use the same ones.
// name, English, French, Spanish
#define PORT_STRINGS(X) \
    /* battle */ \
    X(NotEnoughTp, "Not enough TP.", "Pas assez de TP.", "No tienes suficientes TP.") \
    X(NotDrunkEnough, "You're not drunk enough for this card.", "Tu n'es pas assez ivre pour cette carte.", "No estás lo bastante ebrio para esta carta.") \
    X(NoEffect, "This card would have no effect.", "Cette carte n'aurait aucun effet.", "Esta carta no tendría ningún efecto.") \
    X(GlassUnavailable, "This glass isn't available.", "Ce verre n'est pas disponible.", "Este vaso no está disponible.") \
    X(Turn, "Turn {0}", "Tour {0}", "Turno {0}") \
    X(RuleStarts, "Femme sets a rule: {0}", "Femme impose une règle : {0}", "Femme impone una regla: {0}") \
    X(RuleEnds, "Rule over: {0}", "Fin de la règle {0}", "Fin de la regla {0}") \
    X(YouDraw, "You draw {0}", "Tu pioches {0}", "Robas {0}") \
    X(GlassesServed, "The glasses are served.", "Les verres sont servis.", "Los vasos están servidos.") \
    X(YouPlay, "You play {0}", "Tu joues {0}", "Juegas {0}") \
    X(GlassHolds, "Glass {0}: {1}", "Verre {0} : {1}", "Vaso {0}: {1}") \
    X(YouTakeGlass, "You take glass {0}", "Tu prends le verre {0}", "Coges el vaso {0}") \
    X(FamTakesGlass, "Femme takes glass {0}", "Femme prend le verre {0}", "Femme coge el vaso {0}") \
    X(YouDrink, "You drink: {0}", "Tu bois : {0}", "Bebes: {0}") \
    X(FamDrinks, "Femme drinks: {0}", "Femme boit : {0}", "Femme bebe: {0}") \
    X(AlcoholChanges, "{0}: alcohol {1} > {2}", "{0} : alcool {1} > {2}", "{0}: alcohol {1} > {2}") \
    X(You, "You", "Toi", "Tú") \
    X(Halved, "You only take half of it!", "Tu n'encaisses que la moitié !", "¡Solo te afecta la mitad!") \
    X(CoinWon, "Heads or tails... you're still standing!", "Pile ou face... tu tiens debout !", "Cara o cruz... ¡sigues en pie!") \
    X(CoinLost, "Heads or tails... missed.", "Pile ou face... raté.", "Cara o cruz... has fallado.") \
    X(Victory, "VICTORY", "VICTOIRE", "VICTORIA") \
    X(Defeat, "DEFEAT", "DÉFAITE", "DERROTA") \
    X(PlayOrPass, "Play a card, or pass.", "Joue une carte, ou passe.", "Juega una carta o pasa.") \
    X(PickGlasses, "Choose your glasses.", "Choisis tes verres.", "Elige tus vasos.") \
    X(PickGlass, "Choose your glass.", "Choisis ton verre.", "Elige tu vaso.") \
    X(WhichGlass, "Which glass do you want to see?", "Quel verre veux-tu voir ?", "¿Qué vaso quieres ver?") \
    X(CardReveal, "Shows a glass.", "Montre un verre.", "Muestra un vaso.") \
    X(CardRevealMore, " {0}% chance to see another one.", " {0} % de chances d'en voir un autre.", " {0} % de probabilidad de ver otro.") \
    X(CardLower, "Alcohol -{0}, limit -{1}.", "Alcool -{0}, limite -{1}.", "Alcohol -{0}, límite -{1}.") \
    X(CardExtra, "Extra glasses to drink this turn: {0}.", "Verres à boire en plus ce tour : {0}.", "Vasos extra que beber este turno: {0}.") \
    X(CardExtraHalf, " {0}% chance to take only half.", " {0} % de chances de n'encaisser que la moitié.", " {0} % de probabilidad de que solo te afecte la mitad.") \
    X(NeedsDrunk, "Requires {0} intoxication.", "Il faut {0} d'ivresse.", "Requiere {0} de cogorza.") \
    X(NextLevelAt, "Level {0} at {1} intoxication.", "Niveau {0} à {1} d'ivresse.", "Nivel {0} con {1} de cogorza.") \
    X(BattleCoins, "Coins {0}", "Pièces {0}", "Monedas {0}") \
    X(Continue, "A or touch: continue", "A ou toucher : continuer", "A o tocar: continuar") \
    X(SpeedUp, "A or touch: speed up", "A ou toucher : accélérer", "A o tocar: acelerar") \
    X(Quit, "START: quit", "START : quitter", "START: salir") \
    X(UnknownContent, "Unknown content.", "Contenu inconnu.", "Contenido desconocido.") \
    X(DrinkInfo, "{0}: alcohol {1}", "{0} : alcool {1}", "{0}: alcohol {1}") \
    X(ShortLevel, "Lv. {0}", "Niv. {0}", "Nv. {0}") \
    X(NoCards, "No cards in hand.", "Aucune carte en main.", "No tienes cartas en la mano.") \
    X(ChooseButton, "Choose (A)", "Choisir (A)", "Elegir (A)") \
    X(PlayButton, "Play (A)", "Jouer (A)", "Jugar (A)") \
    X(CancelButton, "Cancel (B)", "Annuler (B)", "Cancelar (B)") \
    X(PassButton, "Pass (X)", "Passer (X)", "Pasar (X)") \
    /* bar room */ \
    X(FamLost, "I lost... Shall we go again?", "J'ai perdu... On remet ça ?", "He perdido... ¿Otra ronda?") \
    X(WonReward, "Victory! +{0} coins, +{1} experience.", "Victoire ! +{0} pièces, +{1} d'expérience.", "¡Victoria! +{0} monedas, +{1} de experiencia.") \
    X(LostReward, "Defeat. +{0} coins, +{1} experience.", "Défaite. +{0} pièces, +{1} d'expérience.", "Derrota. +{0} monedas, +{1} de experiencia.") \
    X(LevelUp, "Level {0}! Your limit rises to {1}.", "Niveau {0} ! Ta limite d'ivresse monte à {1}.", "¡Nivel {0}! Tu límite sube a {1}.") \
    X(SoulsAppeared, "Souls have appeared in the room.", "Des âmes sont apparues dans la salle.", "Han aparecido almas en la sala.") \
    X(FamWaits, "Let me know when you want to play.", "Fais-moi signe quand tu veux jouer.", "Avísame cuando quieras jugar.") \
    X(TalkToFam, "Talk to Femme", "Parler à Femme", "Hablar con Femme") \
    X(WanderingSoul, "Wandering soul", "Âme errante", "Alma errante") \
    X(LookAtDoor, "Look at the door", "Regarder la porte", "Mirar la puerta") \
    X(ActPrompt, "A: {0}", "A : {0}", "A: {0}") \
    X(DoorClosed, "It's closed.", "C'est fermé.", "Está cerrada.") \
    X(Fight, "Challenge Femme", "Affronter Femme", "Competir contra Femme") \
    X(KeepSearching, "Keep searching", "Continuer à chercher", "Seguir buscando") \
    X(ShareDrink, "Have a drink with Femme", "Boire un verre avec Femme", "Tomar una copa con Femme") \
    X(SoulOffer, "If you want my power, swallow me.", "Si tu veux mon pouvoir, avale-moi.", "Si quieres mi poder, trágame.") \
    X(Swallow, "Swallow", "Avaler", "Tragar") \
    X(DontSwallow, "Don't swallow", "Ne pas avaler", "No tragar") \
    X(WithPrice, "{0} ({1} coins)", "{0} ({1} pièces)", "{0} ({1} monedas)") \
    X(SoulCardLevel, "Your cards can reach level {0}, depending on your intoxication.", "Tes cartes peuvent atteindre le niveau {0}, selon ton ivresse.", "Tus cartas pueden alcanzar el nivel {0}, según tu cogorza.") \
    X(SoulMaxAlcohol, "Your limit increases by {0}.", "Ta limite d'ivresse augmente de {0}.", "Tu límite aumenta en {0}.") \
    X(SoulNextMax, "Next battle: limit +{0}.", "Prochain combat : limite d'ivresse +{0}.", "Próximo combate: límite +{0}.") \
    X(SoulNextCoins, "Next battle: coins earned x{0}.", "Prochain combat : gain de pièces x{0}.", "Próximo combate: monedas ganadas x{0}.") \
    X(SoulNextCards, "Next battle: extra cards: {0}, and they require less intoxication.", "Prochain combat : cartes en plus : {0}, et moins d'ivresse demandée.", "Próximo combate: cartas extra: {0}, y requieren menos cogorza.") \
    X(LetsDrink, "Come on, let's drink!", "Allez, on boit !", "¡Venga, a beber!") \
    X(Cheers, "Cheers! It's better together, isn't it?", "Santé ! C'est meilleur à deux, non ?", "¡Salud! Sabe mejor en compañía, ¿no?") \
    X(BothStartDrunk, "Next duel, you will both start with 1 intoxication.", "Au prochain duel, vous commencerez tous les deux avec 1 d'ivresse.", "En el próximo duelo, los dos empezaréis con 1 de cogorza.") \
    X(SoulAccept, "Drink me down in one gulp.", "Bois-moi d'un trait.", "Bébeme de un trago.") \
    X(MissingCoins, "Coins missing: {0}.\nWin battles to earn more.", "Pièces manquantes : {0}.\nGagne des combats pour en avoir plus.", "Monedas que faltan: {0}.\nGana combates para conseguir más.") \
    X(SwallowedSouls, "Swallowed souls", "Âmes avalées", "Almas tragadas") \
    X(NoSouls, "None yet. Look for them in the room.", "Aucune pour l'instant. Cherche-les dans la salle.", "Ninguna por ahora. Búscalas en la sala.") \
    X(Cards, "Cards", "Cartes", "Cartas") \
    X(UnlockedLevel, "Unlocked level: {0}/4", "Niveau débloqué : {0}/4", "Desbloqueado: {0}/4") \
    X(CloseButton, "Close (B)", "Fermer (B)", "Cerrar (B)") \
    X(AtDrunk, "drunk {0}", "ivresse {0}", "cogorza {0}") \
    X(Locked, "locked", "à débloquer", "bloqueado") \
    X(MenuRevealMore, "{0}%: a second one too", "{0} % : un deuxième aussi", "{0} %: también un segundo") \
    X(MenuLower, "Intoxication -{0}\nLimit -{1}", "Ivresse -{0}\nLimite -{1}", "Cogorza -{0}\nLímite -{1}") \
    X(MenuExtra, "One more glass.", "Un verre de plus.", "Un vaso más.") \
    X(MenuExtraHalf, "{0}%: half the alcohol", "{0} % : moitié d'ivresse", "{0} %: mitad de alcohol") \
    X(SwallowCardSouls, "Swallow the\ncard souls", "Avale les âmes\ndes cartes", "Traga las almas\nde las cartas") \
    X(Level, "Level {0} ({1}/{2})", "Niveau {0} ({1}/{2})", "Nivel {0} ({1}/{2})") \
    X(LevelMax, "Level {0} (max)", "Niveau {0} (max)", "Nivel {0} (máx.)") \
    X(Coins, "{0} coins", "{0} pièces", "{0} monedas") \
    X(DrinkEffect, "Next duel: you both start with 1 intoxication.", "Prochain duel : 1 d'ivresse au départ, pour vous deux.", "Próximo duelo: los dos empezáis con 1 de cogorza.") \
    X(RoundInfo, "Round {0}: Femme's limit {1}, yours {2}", "Manche {0} : limite de Femme {1}, la tienne {2}", "Ronda {0}: límite de Femme {1}, el tuyo {2}") \
    X(SoulsToFind, "Souls to find: {0}", "Âmes à trouver : {0}", "Almas por encontrar: {0}") \
    X(CardsButton, "Cards (Y)", "Cartes (Y)", "Cartas (Y)") \
    X(ActButton, "Act (A)", "Agir (A)", "Actuar (A)") \
    /* title and setup */ \
    X(TitlePlay, "A or touch: play", "A ou toucher : jouer", "A o tocar: jugar") \
    X(Unofficial, "Unofficial port, for personal use.", "Portage non officiel, à usage personnel.", "Port no oficial, para uso personal.") \
    X(NoDsp, "No sound: dump the DSP firmware first (Rosalina menu, Miscellaneous options).", "Pas de son : extrais d'abord le firmware DSP (menu Rosalina, Miscellaneous options).", "Sin sonido: extrae antes el firmware DSP (menú Rosalina, Miscellaneous options).") \
    X(SetupTitle, "Assets needed", "Assets à installer", "Faltan los assets") \
    X(SetupWhy, "Apart from its icon, this port contains nothing from the game: you need your own copy.", "À part son icône, ce portage ne contient rien du jeu : il faut le tien.", "Salvo su icono, este port no contiene nada del juego: necesitas tu propia copia.") \
    X(SetupSteps, "1. Install your copy of the game on a PC.\n2. Run the port's converter.\n3. Copy the assets folder here:", "1. Installe ta copie du jeu sur PC.\n2. Lance le convertisseur du portage.\n3. Copie le dossier assets ici :", "1. Instala tu copia del juego en un PC.\n2. Ejecuta el conversor del port.\n3. Copia la carpeta assets aquí:") \
    X(SetupPath, "SD card > 3ds > pukey-3ds > assets", "carte SD > 3ds > pukey-3ds > assets", "tarjeta SD > 3ds > pukey-3ds > assets") \
    X(SetupKeys, "A: try again        START: quit", "A : réessayer        START : quitter", "A: reintentar        START: salir") \
    X(NoAssets, "No assets found on the SD card.", "Aucun asset trouvé sur la carte SD.", "No hay assets en la tarjeta SD.") \
    X(WrongAssets, "These assets were made for another version of the port. Convert your copy again.", "Ces assets ont été faits pour une autre version du portage. Relance la conversion.", "Estos assets son de otra versión del port. Vuelve a convertir tu copia.") \
    X(NotInPack, "Missing from the pack:\n{0}", "Absent du pack :\n{0}", "Falta en el paquete:\n{0}") \
    X(MissingFile, "Missing or unreadable file:\n{0}", "Fichier manquant ou illisible :\n{0}", "Archivo ausente o ilegible:\n{0}") \
    X(DamagedFile, "Damaged file:\n{0}", "Fichier abîmé :\n{0}", "Archivo dañado:\n{0}") \
    X(BadImage, "Invalid image, or not enough memory:\n{0}", "Image invalide, ou mémoire insuffisante :\n{0}", "Imagen no válida o memoria insuficiente:\n{0}") \
    X(BadSound, "Invalid sound, or not enough memory:\n{0}", "Son invalide, ou mémoire insuffisante :\n{0}", "Sonido no válido o memoria insuficiente:\n{0}") \
    X(NoMemory, "Not enough memory:\n{0}", "Mémoire insuffisante :\n{0}", "Memoria insuficiente:\n{0}") \
    X(InvalidLine, "line {0} is invalid: {1}", "ligne {0} invalide : {1}", "línea {0} no válida: {1}") \
    X(MissingSetting, "missing setting: {0}", "réglage manquant : {0}", "falta el ajuste: {0}") \
    X(NotEnoughDrinks, "not enough drinks to fill the glasses", "pas assez de boissons pour remplir les verres", "no hay bebidas suficientes para llenar los vasos") \
    X(EmptyProgress, "rewards, a level and a round are required", "il faut les gains, un niveau et une manche", "hacen falta las recompensas, un nivel y una ronda")

enum class Str {
#define X(name, en, fr, es) name,
    PORT_STRINGS(X)
#undef X
    Count
};

void setLanguage(Language language); // English until this is called
Language language();
const char* languageCode(Language language); // "en", "fr", "es"

const char* rawString(Str id, Language language); // with its {0}, {1}...
std::string tr(Str id, std::initializer_list<std::string> args = {});
inline std::string tr(Str id, int a) { return tr(id, {std::to_string(a)}); }
inline std::string tr(Str id, int a, int b) { return tr(id, {std::to_string(a), std::to_string(b)}); }
inline std::string tr(Str id, int a, int b, int c) { return tr(id, {std::to_string(a), std::to_string(b), std::to_string(c)}); }
