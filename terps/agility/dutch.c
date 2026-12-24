/*  dutch.c -- support for the Dutch-translated AGT 1.x runtime        */
/* The game "Querido" ships with its own RUN.EXE, in which the built-in
   verbs, the grammar words and the standard messages are all Dutch, and
   which has seven extra verbs after the dummy verbs.  Its data files
   are recognised by the seven extra synonym lines in the .DA1 file.
   The words and most of the messages below come from that RUN.EXE.    */

#include <ctype.h>
#include <string.h>
#include "agility.h"
#include "interp.h"
#include "exec.h"
#include "dutch.h"


/*-------------------------------------------------------------------*/
/* Vocabulary                                                        */
/*-------------------------------------------------------------------*/

/* Same verbs in the same order as verbdef[] in language.c */
static const char dutch_verbdef[]=
"noord n. zuid z. oost o. west w." 
"noordoost no. noordwest nw. zuidoost zo. zuidwest zw."
"omhoog h. omlaag l."
"betreed binnen beklim klim stap spring ga&in ga&door klim&in klim&door "
"stap&in spring&in ga&naar."
"verlaat ga&uit klim&uit stap&uit. special."
"werp gooi smijt, naar in aan op tegen overheen binnenin;"
"open , met; sluit; steek sluit&af, met; ontsluit, met;"
"kijk k. onderzoek b bekijk check kijk&naar;"
"change_locations change_location loop vaar roei ren;"
"lees; eet; drink; score! dood wurg sla vecht fight, met;"
"wacht ww. schreeuw gil shout."
"zet stop plaats, in met binnen nabij achter boven onder op;"
"einde e quit! vertel praat praat&met praat&tegen, aan over;"
"inventaris i. pak neem; vraag, over aan voor;"
"draai, aan uit; duw druk, met; trek; speel;"
"lijst. toon vertoon, aan; leg leg&neer;"
"listexit x exits toon&exits list_exits."
"brief! verbose! save! restore!"
"ontsteek steek&aan zet&aan draai&aan start; "
"doof blus zet&uit draai&uit; schiet schiet&op, naar met op;"
"help. draag trek&aan; verwijder trek&uit;"
"script! unscript! magic_word. view; after."
"instructies instructions ins!"
"herhaal hh. herstart restart! oops; undo. notify!"
"listexit_on exits&aan!"
"listexit_off exits&uit!"
"agildebug agtdebug! log! logoff log&off log&close! replay!"
"replay_step replay&step! menu! replay_fast replay&fast."
"sound sound_on sound&on! sound_off sound&off! introduction intro!"
"dir_addr.";

/* The extra verbs, which follow the dummy verbs.  The sixth and seventh
   ("einde" and "gan") are not used by Querido. */
static const char *const dutch_extra_verb[DUTCH_EXTRA_VERBS]={
  "ga","spring_","klim_","beklim_","stap_","extra_verb6","extra_verb7"};

/* Non-canonical built-in forms; compare old_verb_str[] there */
static const char *const dutch_old_verb_str[]={
  "n","z","o","w","no","nw","zo","zw","h","l","binnen","gooi","smijt","k",
  "b","check","wurg","sla","gil","stop","plaats","e","praat","i","neem",
  "druk","x","blus","ww","hh",NULL};

/* Same words in the same order as ext_voc[] in language.c.  The words used
   only inside game files (verb, noun, scene...) stay as they are. */
static const char *const dutch_voc[]=
{"de","mijn","het","een",
    "dan",".",";","en", "," , "zijn_", "alles","undo", "kijk","hh",
    "pick","ga","exits","praat","neem","deur","herhaal","maar","behalve",
   "scene","allemaal","listexit","listexits","sluit",
   "verb","noun","adjective","prep","object","name","step",
   " any","een_van","beide","iedereen","elkeen",
   "hij","zij","het_","ze","hem","haar","hen","is","zijn","oeps",
   "was","waren","schreeuw",
   "in","uit","binnen","naar","aan","overheen","binnenin","met","nabij","voor",
   "van","achter","naast","op","af","onder","vanaf","door",
   "richting","jegens","tussen","rond","bovenop","doorheen",
   "bij","boven","omhoog","omlaag",
   "over"};

typedef char dutch_voc_size_check[(sizeof dutch_voc/sizeof dutch_voc[0])
				  ==wabout+1 ? 1 : -1];

static const char *const dutch_directions[NUM_DIRS]={"noord","zuid","oost","west",
  "noordoost","noordwest","zuidoost","zuidwest","omhoog","omlaag",
  "binnen","buiten"};


/*-------------------------------------------------------------------*/
/* Messages                                                          */
/*-------------------------------------------------------------------*/

/* By standard message number; those the runtime lacks are NULL */
static const char *const dutch_msgs[SM_LAST+1]={
  [SM_PROMPT]="Wat ga je nu doen? > ",
  [SM_NOUN_NOT_HERE]="Ik zie hier geen $noun$.",
  [SM_OBJECT_NOT_HERE]="Bij $verb$ hoort dat voorzetsel niet.",
  [SM_NO_ALL]="Niet alles tegelijk graag!",
  [SM_ROOM_DARK]="Het is donker. Je ziet helemaal niets.",
  [SM_ROOM_DARK_SPECIAL]="Het is donker. Je ziet helemaal niets.",
  [SM_TAKEN]="Je voegt een $adjective$ $noun$ toe aan je bezit.",
  [SM_DROPPED]="OK.",
  [SM_PUT_NOT_A_NOUN]="Dat is niet mogelijk.",
  [SM_PUT_A_CREATURE]="Dat is niet mogelijk.",
  [SM_PUT_ON_CREATURE]="Dat is niet mogelijk.",
  [SM_CANT_GO]="Je kunt van hier uit niet die kant op.",
  [SM_WAY_BLOCKED]="Je weg wordt geblokkeerd!",
  [SM_CREATURE_ANGRIER]="$c_name$ wordt bozer en bozer!",
  [SM_CREATURE_ATTACKS]="$c_name$ valt plotseling aan!",
  [SM_KILLED_BY_THING]=
    "Je probeert je te verdedigen, maar $c_name$ maakt je toch af.",
  [SM_KILLED_BY_PERSON]=
    "Je probeert je te verdedigen, maar $c_name$ maakt je toch af.",
  [SM_EXAMINE_DARK]="Het is veel te donker om iets te zien.",
  [SM_EXAMINE_DARK_SPECIAL]="Het is veel te donker om iets te zien.",
  [SM_DOOR_LOCKED]="Je ziet een gesloten deur.",
  [SM_DOOR_UNLOCKED]="Je ziet een doodnormale deuropening.",
  [SM_LISTEXIT_DARK]="Het is veel te donker om iets te zien.",
  [SM_GET_ALL_NONE]="Er valt hier niets te pakken!",
  [SM_GET_DOOR]="Je kunt de deur niet meenemen.",
  [SM_GET_DOORWAY]="Je kunt de deuropening niet meenemen.",
  [SM_GET_ALREADY]="Je bezit er trouwens al een!",
  [SM_GET_NOT_HERE]="Ik zie hier geen $noun$.",
  [SM_GET_CANT]="Sorry, maar dat is niet mogelijk.",
  [SM_GET_HOSTILE]="$noun$ lijkt niet erg te willen meewerken.",
  [SM_GET_CREATURE]="$noun$ lijkt niet erg te willen meewerken.",
  [SM_WEAR_ALL_NONE]="Hier valt niets aan te trekken!",
  [SM_WEAR_ALREADY]="Je hebt dat al aan.",
  [SM_WEAR_DONE]="Je draagt nu een $noun$.",
  [SM_WEAR_HOSTILE]="$noun$ lijkt niet erg te willen meewerken.",
  [SM_WEAR_CREATURE]="$noun$ lijkt niet erg te willen meewerken.",
  [SM_DROP_ALL_NONE]="Je draagt helemaal niets!",
  [SM_REMOVE_ALL_NONE]="Je hebt niets aan om uit te trekken!",
  [SM_DONT_HAVE]="Je bezit helemaal geen $noun$.",
  [SM_THROW_BAD_PREP]="Niet alles tegelijk graag!",
  [SM_ATTACK_KILLS_HOSTILE]=
    "Het is een voltreffer! $object$ lost op in een wolk rode rook.",
  [SM_ATTACK_HOSTILE]="Dat heeft niet veel effect.",
  [SM_ATTACK_FAILS_HOSTILE]="Dat heeft niet veel effect.",
  [SM_ATTACK_KILLS]=
    "Het is een voltreffer! $object$ lost op in een wolk rode rook.",
  [SM_ATTACK_FAILS]="Dat heeft niet veel effect.",
  [SM_THROW_AT_ITSELF]="Dat is niet mogelijk.",
  [SM_THROW_LIQUID_ON]=
    "De vloeistof doordrenkt $object$, maar verdampt snel.",
  [SM_THROW_LIQUID_INTO]="De vloeistof verdampt snel.",
  [SM_THROW_BOUNCES]="$noun$ landt er met een klap naast.",
  [SM_THROW_LANDS_INSIDE]="OK ($noun$ nu in $object$).",
  [SM_PUT_CANT_MOVE]="Sorry, maar er is geen beweging in te krijgen.",
  [SM_PUT_ON_ITSELF]="Dat is helaas niet mogelijk.",
  [SM_PUT_NOT_HERE]="Ik zie hier geen $noun$.",
  [SM_PUT_BAD_OBJECT]="Dat is helaas niet mogelijk.",
  [SM_PUT_NOT_OPEN]="Dat is helaas niet mogelijk ($object$ is niet open!)",
  [SM_PUT_NO_ROOM]="Dat lukt niet ($noun$ past niet in $object$).",
  [SM_PUT_DONE]="OK ($noun$ nu $prep$ $object$).",
  [SM_PUT_NO_OBJECT]="Bij $verb$ hoort dat voorzetsel niet.",
  [SM_OPEN_DOOR_LOCKED]="Je dient $noun$ eerst te ontsluiten!",
  [SM_OPEN_DOOR_ALREADY]="??? ($noun$ al open!)",
  [SM_OPEN_ALL_NONE]="Hier valt niets te openen!",
  [SM_OPEN_BAD_PREP]="Niet alles tegelijk graag!",
  [SM_OPEN_NOT_HERE]="Ik zie hier geen $noun$.",
  [SM_OPEN_KEY_NOT_HERE]="Bij $verb$ hoort dat voorzetsel niet.",
  [SM_OPEN_CANT]="Dat is niet mogelijk ($noun$ niet te openen).",
  [SM_OPEN_ALREADY]="??? ($noun$ al open!)",
  [SM_OPEN_LOCKED]="Je dient dat eerst te ontsluiten!",
  [SM_OPEN_WITH_DONE]="OK ($noun$ nu open).",
  [SM_OPEN_DONE]="OK ($noun$ nu open).",
  [SM_CLOSE_ALL_NONE]="Er valt hier niets te sluiten!",
  [SM_CLOSE_DOOR_ALREADY]="De deur is al afgesloten!",
  [SM_CLOSE_DOOR_CANT]="Dat lukt niet.",
  [SM_CLOSE_NOT_HERE]="Ik zie hier geen $noun$.",
  [SM_CLOSE_CANT]="Dat lukt niet ($noun$ niet te sluiten).",
  [SM_CLOSE_ALREADY]="??? ($noun$ al gesloten!)",
  [SM_CLOSE_DONE]="OK ($noun$ nu gesloten).",
  [SM_SHOOT_NOT_CREATURE]="Vijandigheid heeft een of ander doel nodig.",
  [SM_BARE_HANDS_HOSTILE]="$noun$ glijdt onder je handen vandaan.",
  [SM_BARE_HANDS]="$noun$ glijdt onder je handen vandaan.",
  [SM_ATTACK_NOT_CREATURE]="Vijandigheid heeft een of ander doel nodig.",
  [SM_SHOOT_NO_WEAPON]="Je dient aan te geven waarmee.",
  [SM_SHOOT_NOT_WEAPON]="Schieten met een $object$ is niet erg zinvol!",
  [SM_SHOOT_NOT_SHOOTABLE]="Schieten met een $object$ is niet erg zinvol!",
  [SM_SHOOT_NO_AMMO]="Het lukt niet ($object$ is leeg!)",
  [SM_GETTING_WEAPON_FIRST]="(Je pakt eerst $object$)",
  [SM_SHOOT_KILLS_HOSTILE]=
    "Het is een voltreffer! $noun$ lost op in een wolk rode rook.",
  [SM_SHOOT_FAILS_HOSTILE]=
    "Je richt en haalt de trekker over. Dat heeft niet veel effect.",
  [SM_SHOOT_KILLS]=
    "Het is een voltreffer! $noun$ lost op in een wolk rode rook.",
  [SM_SHOOT_FAILS]=
    "Je richt en haalt de trekker over. Dat heeft niet veel effect.",
  [SM_UNLOCK_ALL_NONE]="Hier valt niets te ontsluiten!",
  [SM_UNLOCK_DOOR_CANT]="Dat blijkt niet mogelijk.",
  [SM_UNLOCK_DOOR_ALREADY]="Alle deuren zijn al ontsloten!",
  [SM_UNLOCK_NO_KEY]="Je moet aangeven waarmee.",
  [SM_UNLOCK_DONT_HAVE_KEY]="Je bezit helemaal geen $object$.",
  [SM_UNLOCK_CANT]="Dat blijkt niet mogelijk.",
  [SM_UNLOCK_ALREADY]="??? (dat is al gebeurd!)",
  [SM_UNLOCK_IS_OPEN]="??? ($noun$ al open!)",
  [SM_UNLOCK_DONE]="OK ($noun$ nu met $object$ ontsloten).",
  [SM_LOCK_ALL_NONE]="Er valt hier niets te sluiten!",
  [SM_LOCK_DOOR_ALREADY]="De deur is al afgesloten!",
  [SM_LOCK_DOOR_CANT]="Dat blijkt niet mogelijk.",
  [SM_LOCK_BAD_PREP]="Niet alles tegelijk graag!",
  [SM_LOCK_DONT_HAVE_KEY]="Je bezit helemaal geen $object$.",
  [SM_LOCK_CANT]="Dat blijkt niet mogelijk.",
  [SM_LOCK_ALREADY]="??? (dat is al gebeurd!)",
  [SM_LOCK_IS_OPEN]="De $noun$ moet dicht zijn om te kunnen sluiten!",
  [SM_LOCK_DONE]="OK ($noun$ nu gesloten met $object$).",
  [SM_EAT_ALL_NONE]="Er valt hier niets te eten!",
  [SM_EAT_CANT]="Dat is hier niet om op te eten!",
  [SM_DRINK_ALL_NONE]="Er valt hier niets te drinken!",
  [SM_DRINK_NOT_HERE]="Ik zie hier geen $noun$.",
  [SM_DRINK_CANT]="Dat is hier niet om op te drinken.",
  [SM_CONSUMED]="OK.",
  [SM_POISONOUS]="Helaas, $noun$ blijkt giftig te zijn.",
  [SM_CARRYING]="Je bezit het volgende:",
  [SM_EMPTY_HANDED]="Je bezit helemaal niets.",
  [SM_WEARING]="Je draagt het volgende:",
  [SM_READ_NOT_HERE]="Ik zie hier geen $noun$.",
  [SM_READ_CANT]="Dat is moeilijk te lezen...laat me $noun$ beschrijven.",
  [SM_LIGHT_CANT]="Sorry, geen idee hoe $noun$ aan te steken.",
  [SM_LIGHT_ALREADY]="??? ($noun$ al aan!)",
  [SM_TURN_ON_ALREADY]="??? ($noun$ al aan!)",
  [SM_LIGHT_DONE]="OK ($noun$ nu aan).",
  [SM_TURN_ON_DONE]="OK ($noun$ nu aan).",
  [SM_EXTINGUISH_CANT]="Sorry, geen idee hoe $noun$ te doven.",
  [SM_EXTINGUISH_ALREADY]="??? ($noun$ niet eens aan!)",
  [SM_TURN_OFF_ALREADY]="??? ($noun$ niet eens aan!)",
  [SM_EXTINGUISH_DONE]="OK ($noun$ nu uit).",
  [SM_TURN_OFF_DONE]="OK ($noun$ nu uit).",
  [SM_QUIT_ASK]="Wil je werkelijk eindigen? (j/n)",
  [SM_QUIT_DONE]="OK - einde spel.",
  [SM_YOU_DIED]="Je bent het hoekje omgegaan.",
  [SM_YOU_WON]="*** Gefeliciteerd. Je hebt het spel gewonnen. ***",
  [SM_TIME_PASSES]="De tijd verstrijkt...",
  [SM_YELL]="YYYYAAAAAAAUUUUUUGGGGGGGHHHHHHH YAI YAI YOW! AAAAUUUUGGGHHHH!!",
  [SM_RESURRECT_ASK]="Wil je weer tot leven worden gebracht",
  [SM_RESURRECT_ASK_AGAIN]="Wil je weer tot leven worden gebracht",
  [SM_NO_LIVES_LEFT]="Je kunt niet nog een keer tot leven worden gebracht.",
  [SM_RESURRECTED]="Het is je weer gelukt!",
  [SM_TELL_NO_ALL]="Je kunt maar met een persoon tegelijk praten!",
  [SM_TELL_NOT_CREATURE]=
    "Dat is tamelijk zinloos ($noun$ zegt niets terug!)",
  [SM_ASK_NO_ALL]="Je kunt maar met een persoon tegelijk praten!",
  [SM_ASK_NOT_CREATURE]="Dat blijkt zinloos ($noun$ kan niet antwoorden!)",
  [SM_TURN_CREATURE]="Dat blijkt niet mogelijk.",
  [SM_TURN_CANT]="Dat blijkt niet mogelijk.",
  [SM_PUSH_THING_HOSTILE]="Hij gromt en doet een uitval naar je handen.",
  [SM_PUSH_THING]=
    "Er verschijnt een vriendelijke glimlach wanneer je $noun$ aanraakt.",
  [SM_PUSH_PERSON_HOSTILE]="Een gegrom klinkt.",
  [SM_PUSH_PERSON]=
    "Hij lijkt het niet erg te vinden dat je zachtjes tegen hem aanduwt.",
  [SM_PUSH_CANT]="Je aanraking heeft geen effect.",
  [SM_PULL_CREATURE]="Dat heeft geen enkel effect.",
  [SM_PULL_CANT]="Dat heeft geen enkel effect.",
  [SM_PLAY_CREATURE]="Daarmee spelen heeft niet veel zin!",
  [SM_PLAY_CANT]="Je speelt er een tijdje mee. Er gebeurt niets bijzonders.",
  [SM_CHANGE_NOT_HERE]="Ik zie hier geen $noun$.",
  [SM_CHANGE_CREATURE]="Er gebeurt niets bijzonders.",
  [SM_CHANGE_NO_EFFECT]="Er gebeurt niets bijzonders.",
  [SM_SPECIAL_NO_EFFECT]="Er gebeurt helemaal niets.",
  [SM_DOOR_AS_OBJECT]="Dat is niet mogelijk.",
  [SM_NO_NOUN]="Je moet een voorwerp aangeven!",
  [SM_CANT_DO_THAT]="Dat blijkt niet mogelijk.",
  [SM_AGAIN_NOTHING]="Er valt nog niets te herhalen.",
  [SM_OPEN_CONTENTS]="Daarin zie je het volgende:",
  [SM_SHOOT_AIR]="Je vuurt een schot in de lucht.",
  [SM_PUT_REFUSED]="$object$ lijkt niet erg te willen meewerken.",
  [SM_TAKES_NO_NOUN]="Bij $verb$ hoort geen voorwerp.",
  [SM_BAD_PREP]="Niet alles tegelijk graag!",
  [SM_ACTOR_REFUSES]="$name$ lijkt niet erg te willen meewerken.",
  [SM_EXAMINE_NOTHING]="Je ziet niets bijzonders.",
  [SM_ACTOR_NOT_HERE]="Noem een of ander levend wezen.",
  [SM_CANT_ENTER]="Je kunt hier niets betreden.",
  [SM_CANT_EXIT]="Je bent nergens in waar je uit kunt.",
  [SM_NO_ALL_AS_OBJECT]="Dat lukt niet met alles tegelijk.",
  [SM_DROP_CANT]="Dat blijkt niet mogelijk.",
  [SM_REMOVE_CANT]="Dat blijkt niet mogelijk.",
  [SM_WEAR_CANT_MOVE]="Sorry, maar er is geen beweging in te krijgen.",
  [SM_WEAR_CANT]="Sorry, maar dat is niet mogelijk.",
  [SM_COUNTERATTACK]="$noun$ valt je aan en je kunt je niet verdedigen.",
  [SM_THROW_NO_ROOM]="Er is niet genoeg ruimte; het valt er weer uit.",
  [SM_ATTACK_WHAT]="Je moet aangeven wat je wilt aanvallen.",
  [SM_UNLOCK_KEY_NOT_HERE]="Bij $verb$ hoort dat voorzetsel niet.",
  [SM_LOCK_NO_KEY]="Je moet aangeven waarmee.",
  [SM_TURN_ON_CANT]="Dat blijkt niet mogelijk.",
  [SM_TURN_OFF_CANT]="Dat blijkt niet mogelijk.",
  [SM_TALK_TO_WHOM]="Noem een of ander levend wezen.",
  [SM_TALK_TO_ABSENT]="Noem een of ander levend wezen.",
  [SM_REMOVE_NOT_WORN]="Je hebt dat niet aan.",
  [SM_NO_OBJECT]="Je moet ook een voorzetsel en een object aangeven!",
  [SM_THROW_CANT_MOVE]="Sorry, maar er is geen beweging in te krijgen.",
  [SM_TAKING_OFF_FIRST]="(Je trekt het eerst uit)",
  [SM_VIEW_CANT]="Dat blijkt niet mogelijk.",
  [SM_NUMBER_PROMPT]="Geef een getal. ",
  [SM_GIVES_LIGHT]=" (geeft licht)",
  [SM_CARRIED_BY]="(Gedragen door",
  [SM_INSIDE]=" (In",
  [SM_NO_EXITS]="Klaarblijkelijke richtingen: GEEN",
  [SM_EXITS]="Klaarblijkelijke richtingen:",
  [SM_SCORE_UP]="  [Je score is zojuist gestegen]",
  [SM_UNKNOWN_ACTOR]="Ik ken '$word$' niet.",
  [SM_UNKNOWN_VERB]="Mij is '$word$' als werkwoordsvorm helaas onbekend.",
  [SM_NO_MULTIPLE_NOUNS]="Niet alles tegelijk graag!",
  [SM_NO_MULTIPLE_OBJECTS]="Niet alles tegelijk graag!",
  [SM_UNKNOWN_NOUN]="Ik ken '$word$' als zelfstandig naamwoord helaas niet.",
  [SM_UNKNOWN_NOUN_PRONOUN]="Ik weet niet waar '$word$' naar verwijst.",
  [SM_UNKNOWN_OBJECT]=
    "Ik ken '$word$' als zelfstandig naamwoord helaas niet.",
  [SM_UNKNOWN_OBJECT_PRONOUN]="Ik weet niet waar '$word$' naar verwijst.",
  [SM_EXTRA_INPUT]="De zin bevat teveel woorden: \"$word$...\"",
  [SM_NOUN_UNCLEAR]="Ik zie dat hier helemaal niet.",
  [SM_ANSWER_UNCLEAR]="Ik begrijp niet wat je bedoelt.",
};

/* The Dutch runtime's own text for standard message msgid, or NULL */
static const char *dutch_sysmsg(int msgid)
{
  /* Games choose numbers too, with the ErrMessage tokens */
  if (msgid<=SM_NONE || msgid>SM_LAST) return NULL;
  return dutch_msgs[msgid];
}

/* By runtime_str_id */
static const char *const dutch_strs[RS_COUNT]={
  [RS_AS_YOU_WISH]="Zoals je wilt...",
  [RS_DO_YOU_MEAN]="Bedoel je",
  [RS_COMMA_OR]=", of",
  [RS_OR]=" of",
  [RS_THE]=" de ",
  [RS_YES_OR_NO]="Antwoord met ja of nee: ",
  [RS_END_ASK]=("Wil je opnieuw beginnen (restart), een situatie "
		"terughalen (restore) of stoppen (einde)? ")
};

/* The Dutch runtime's SCORE.  score and turns come from the caller so
   that the tools, which link this file, need no interpreter state. */
static void dutch_print_score(long score, long turns)
{
  char s[160];
  int i,rmcnt,totroom;

  for(rmcnt=totroom=0,i=0;i<room_count();i++)
    if (!room[i].unused) {
      totroom++;
      if (room[i].seen) rmcnt++;
    }
  snprintf(s,sizeof(s),"Je hebt %d locatie(s) bezocht (uit een totaal van %d), "
	   "in %ld beurt(en).",rmcnt,totroom,turns);
  writeln(s);
  snprintf(s,sizeof(s),"Je score bedraagt %ld uit een mogelijk totaal van %ld "
	   "punten.",score,(long)max_score);
  writeln(s);
}


/*-------------------------------------------------------------------*/
/* Input                                                             */
/*-------------------------------------------------------------------*/

static rbool same_word(const char *s, int len, const char *word)
{
  for(;len>0;len--,s++,word++)
    if (tolower((uchar)*s)!=*word) return 0;
  return *word==0;
}

static void dutch_clause(char *s, int len)
/* The Dutch runtime splits some verbs: LEG X NEER, TREK X AAN and TREK X UIT
   are the verbs LEG NEER, TREK AAN and TREK UIT, while TREK AAN X means
   "pull X". Reorder one clause in place into the form the parser knows. */
{
  int start[3], size[3];  /* First, second and last word */
  int i, n, last, lastsize, out;
  char *t;

  n=0;last=lastsize=0;
  for(i=0;i<len;) {
    while(i<len && isspace((uchar)s[i])) i++;
    if (i==len) break;
    last=i;
    while(i<len && !isspace((uchar)s[i])) i++;
    lastsize=i-last;
    if (n<2) {start[n]=last;size[n]=lastsize;}
    n++;
  }
  if (n<3) return;

  t=rmalloc(len);
  memset(t,' ',len);
  if ((same_word(s+start[0],size[0],"leg")
       && same_word(s+last,lastsize,"neer"))
      || (same_word(s+start[0],size[0],"trek")
	  && (same_word(s+last,lastsize,"aan")
	      || same_word(s+last,lastsize,"uit")))) {
    out=start[0];
    memcpy(t+out,s+start[0],size[0]);out+=size[0]+1;
    memcpy(t+out,s+last,lastsize);out+=lastsize;
    i=start[0]+size[0];  /* The words in between */
    memcpy(t+out,s+i,last-i);
    memcpy(s,t,len);
  } else if (same_word(s+start[0],size[0],"trek")
	     && same_word(s+start[1],size[1],"aan"))
    memset(s+start[1],' ',size[1]);
  rfree(t);
}

static void dutch_split_verbs(char *s)
{
  int len;

  for(;*s!=0;s+=len+(s[len]!=0)) {
    len=strcspn(s,".;");
    dutch_clause(s,len);
  }
}


const runtime_lang dutch_lang={
  .verbdef=dutch_verbdef,
  .num_extra_verbs=DUTCH_EXTRA_VERBS,
  .extra_verb=dutch_extra_verb,
  .old_verb_str=dutch_old_verb_str,
  .voc=dutch_voc,
  .directions=dutch_directions,
  .strs=dutch_strs,
  .yes_key='j',
  .quit_key='e',   /* EINDE */
  .abbreviations=0,
  .sysmsg=dutch_sysmsg,
  .print_score=dutch_print_score,
  .fix_command=dutch_split_verbs
};
