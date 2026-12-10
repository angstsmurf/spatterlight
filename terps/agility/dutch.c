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

/* Same verbs in the same order as verbdef[] in gamedata.c */
const char dutch_verbdef[]=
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
const char *const dutch_extra_verb[DUTCH_EXTRA_VERBS]={
  "ga","spring_","klim_","beklim_","stap_","extra_verb6","extra_verb7"};

/* Non-canonical built-in forms; compare old_agt_verb_str[] */
const char *const dutch_old_verb_str[]={
  "n","z","o","w","no","nw","zo","zw","h","l","binnen","gooi","smijt","k",
  "b","check","wurg","sla","gil","stop","plaats","e","praat","i","neem",
  "druk","x","blus","ww","hh",NULL};

/* Same words in the same order as ext_voc[] in agil.c.  The words used
   only inside game files (verb, noun, scene...) stay as they are. */
const char *const dutch_voc[]=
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

const char *const dutch_directions[NUM_DIRS]={"noord","zuid","oost","west",
  "noordoost","noordwest","zuidoost","zuidwest","omhoog","omlaag",
  "binnen","buiten"};


/*-------------------------------------------------------------------*/
/* Messages                                                          */
/*-------------------------------------------------------------------*/

/* Indexed by standard message number; the order does not matter. */
static const struct { int id; const char *s; } dutch_msg_table[]={
  {1,"Wat ga je nu doen? > "},
  {6,"Het is donker. Je ziet helemaal niets."},
  {7,"Het is donker. Je ziet helemaal niets."},
  {8,"Je voegt een $adjective$ $noun$ toe aan je bezit."},
  {9,"OK."},
  {10,"Dat is niet mogelijk."},
  {11,"Dat is niet mogelijk."},
  {12,"Dat is niet mogelijk."},
  {13,"Je kunt van hier uit niet die kant op."},
  {14,"Je weg wordt geblokkeerd!"},
  {15,"$c_name$ wordt bozer en bozer!"},
  {16,"$c_name$ valt plotseling aan!"},
  {19,"Het is veel te donker om iets te zien."},
  {20,"Het is veel te donker om iets te zien."},
  {21,"Je ziet een gesloten deur."},
  {22,"Je ziet een doodnormale deuropening."},
  {23,"Het is veel te donker om iets te zien."},
  {24,"Er valt hier niets te pakken!"},
  {25,"Je kunt de deur niet meenemen."},
  {26,"Je kunt de deuropening niet meenemen."},
  {27,"Je bezit er trouwens al een!"},
  {29,"Sorry, maar dat is niet mogelijk."},
  {36,"Hier valt niets aan te trekken!"},
  {37,"Je hebt dat al aan."},
  {42,"Je draagt nu een $noun$."},
  {45,"Je draagt helemaal niets!"},
  {46,"Je hebt niets aan om uit te trekken!"},
  {47,"Je bezit helemaal geen $noun$."},
  {61,"Sorry, maar er is geen beweging in te krijgen."},
  {62,"Dat is helaas niet mogelijk."},
  {64,"Dat is helaas niet mogelijk."},
  {65,"Dat is helaas niet mogelijk ($object$ is niet open!)"},
  {66,"Dat lukt niet ($noun$ past niet in $object$)."},
  {67,"OK ($noun$ nu $prep$ $object$)."},
  {72,"??? ($noun$ al open!)"},
  {77,"Dat is niet mogelijk ($noun$ niet te openen)."},
  {78,"??? ($noun$ al open!)"},
  {79,"Je dient dat eerst te ontsluiten!"},
  {81,"OK ($noun$ nu open)."},
  {82,"OK ($noun$ nu open)."},
  {84,"De deur is al afgesloten!"},
  {85,"Dat lukt niet."},
  {87,"Dat lukt niet ($noun$ niet te sluiten)."},
  {88,"??? ($noun$ al gesloten!)"},
  {89,"OK ($noun$ nu gesloten)."},
  {90,"Vijandigheid heeft een of ander doel nodig."},
  {93,"Vijandigheid heeft een of ander doel nodig."},
  {94,"Je dient aan te geven waarmee."},
  {98,"(Je pakt eerst $object$)"},
  {105,"Alle deuren zijn al ontsloten!"},
  {110,"??? ($noun$ al open!)"},
  {114,"De deur is al afgesloten!"},
  {120,"De $noun$ moet dicht zijn om te kunnen sluiten!"},
  {124,"Dat is hier niet om op te eten!"},
  {127,"Dat is hier niet om op te drinken."},
  {128,"OK."},
  {130,"Je bezit het volgende:"},
  {131,"Je bezit helemaal niets."},
  {132,"Je draagt het volgende:"},
  {136,"??? ($noun$ al aan!)"},
  {138,"OK ($noun$ nu aan)."},
  {141,"??? ($noun$ niet eens aan!)"},
  {143,"OK ($noun$ nu uit)."},
  {145,"Wil je werkelijk eindigen? (j/n)"},
  {146,"OK - einde spel."},
  {147,"Je bent het hoekje omgegaan."},
  {148,"*** Gefeliciteerd. Je hebt het spel gewonnen. ***"},
  {149,"De tijd verstrijkt..."},
  {150,"YYYYAAAAAAAUUUUUUGGGGGGGHHHHHHH YAI YAI YOW! AAAAUUUUGGGHHHH!!"},
  {151,"Wil je weer tot leven worden gebracht"},
  {152,"Wil je weer tot leven worden gebracht"},
  {154,"Het is je weer gelukt!"},
  {182,"Er gebeurt helemaal niets."},
  {183,"Dat is niet mogelijk."},
  {184,"Je moet een voorwerp aangeven!"},
  {185,"Dat blijkt niet mogelijk."},
  {186,"Er valt nog niets te herhalen."},
  {187,"Daarin zie je het volgende:"},
  {190,"Bij $verb$ hoort geen voorwerp."},
  {192,"$name$ lijkt niet erg te willen meewerken."},
  {194,"Je ziet niets bijzonders."},
  {196,"Noem een of ander levend wezen."},
  {197,"Je kunt hier niets betreden."},
  {198,"Je bent nergens in waar je uit kunt."},
  {199,"Dat lukt niet met alles tegelijk."},
  {216,"(Je trekt het eerst uit)"},
  {218,"Geef een getal. "},
  {220," (geeft licht)"},
  {221,"(Gedragen door"},
  {222," (In"},
  {224,"Klaarblijkelijke richtingen: GEEN"},
  {225,"Klaarblijkelijke richtingen:"},
  {229,"Ik ken '$word$' niet."},
  {230,"Mij is '$word$' als werkwoordsvorm helaas onbekend."},
  {231,"Niet alles tegelijk graag!"},
  {232,"Niet alles tegelijk graag!"},
  {233,"Ik ken '$word$' als zelfstandig naamwoord helaas niet."},
  {234,"Ik weet niet waar '$word$' naar verwijst."},
  {235,"Ik ken '$word$' als zelfstandig naamwoord helaas niet."},
  {236,"Ik weet niet waar '$word$' naar verwijst."},
  {238,"De zin bevat teveel woorden: \"$word$...\""},
  {240,"Ik begrijp niet wat je bedoelt."},
  {3,"Ik zie hier geen $noun$."},
  {4,"Bij $verb$ hoort dat voorzetsel niet."},
  {5,"Niet alles tegelijk graag!"},
  {17,"Je probeert je te verdedigen, maar $c_name$ maakt je toch af."},
  {18,"Je probeert je te verdedigen, maar $c_name$ maakt je toch af."},
  {28,"Ik zie hier geen $noun$."},
  {34,"$noun$ lijkt niet erg te willen meewerken."},
  {35,"$noun$ lijkt niet erg te willen meewerken."},
  {43,"$noun$ lijkt niet erg te willen meewerken."},
  {44,"$noun$ lijkt niet erg te willen meewerken."},
  {48,"Niet alles tegelijk graag!"},
  {49,"Het is een voltreffer! $object$ lost op in een wolk rode rook."},
  {50,"Dat heeft niet veel effect."},
  {51,"Dat heeft niet veel effect."},
  {53,"Het is een voltreffer! $object$ lost op in een wolk rode rook."},
  {54,"Dat heeft niet veel effect."},
  {56,"Dat is niet mogelijk."},
  {57,"De vloeistof doordrenkt $object$, maar verdampt snel."},
  {58,"De vloeistof verdampt snel."},
  {59,"$noun$ landt er met een klap naast."},
  {60,"OK ($noun$ nu in $object$)."},
  {63,"Ik zie hier geen $noun$."},
  {70,"Bij $verb$ hoort dat voorzetsel niet."},
  {71,"Je dient $noun$ eerst te ontsluiten!"},
  {73,"Hier valt niets te openen!"},
  {74,"Niet alles tegelijk graag!"},
  {75,"Ik zie hier geen $noun$."},
  {76,"Bij $verb$ hoort dat voorzetsel niet."},
  {83,"Er valt hier niets te sluiten!"},
  {86,"Ik zie hier geen $noun$."},
  {91,"$noun$ glijdt onder je handen vandaan."},
  {92,"$noun$ glijdt onder je handen vandaan."},
  {95,"Schieten met een $object$ is niet erg zinvol!"},
  {96,"Schieten met een $object$ is niet erg zinvol!"},
  {97,"Het lukt niet ($object$ is leeg!)"},
  {99,"Het is een voltreffer! $noun$ lost op in een wolk rode rook."},
  {100,"Je richt en haalt de trekker over. Dat heeft niet veel effect."},
  {101,"Het is een voltreffer! $noun$ lost op in een wolk rode rook."},
  {102,"Je richt en haalt de trekker over. Dat heeft niet veel effect."},
  {103,"Hier valt niets te ontsluiten!"},
  {104,"Dat blijkt niet mogelijk."},
  {106,"Je moet aangeven waarmee."},
  {107,"Je bezit helemaal geen $object$."},
  {108,"Dat blijkt niet mogelijk."},
  {109,"??? (dat is al gebeurd!)"},
  {112,"OK ($noun$ nu met $object$ ontsloten)."},
  {113,"Er valt hier niets te sluiten!"},
  {115,"Dat blijkt niet mogelijk."},
  {116,"Niet alles tegelijk graag!"},
  {117,"Je bezit helemaal geen $object$."},
  {118,"Dat blijkt niet mogelijk."},
  {119,"??? (dat is al gebeurd!)"},
  {122,"OK ($noun$ nu gesloten met $object$)."},
  {123,"Er valt hier niets te eten!"},
  {125,"Er valt hier niets te drinken!"},
  {126,"Ik zie hier geen $noun$."},
  {129,"Helaas, $noun$ blijkt giftig te zijn."},
  {133,"Ik zie hier geen $noun$."},
  {134,"Dat is moeilijk te lezen...laat me $noun$ beschrijven."},
  {135,"Sorry, geen idee hoe $noun$ aan te steken."},
  {137,"??? ($noun$ al aan!)"},
  {139,"OK ($noun$ nu aan)."},
  {140,"Sorry, geen idee hoe $noun$ te doven."},
  {142,"??? ($noun$ niet eens aan!)"},
  {144,"OK ($noun$ nu uit)."},
  {153,"Je kunt niet nog een keer tot leven worden gebracht."},
  {155,"Je kunt maar met een persoon tegelijk praten!"},
  {156,"Dat is tamelijk zinloos ($noun$ zegt niets terug!)"},
  {160,"Je kunt maar met een persoon tegelijk praten!"},
  {161,"Dat blijkt zinloos ($noun$ kan niet antwoorden!)"},
  {164,"Dat blijkt niet mogelijk."},
  {166,"Dat blijkt niet mogelijk."},
  {167,"Hij gromt en doet een uitval naar je handen."},
  {168,"Er verschijnt een vriendelijke glimlach wanneer je $noun$ aanraakt."},
  {169,"Een gegrom klinkt."},
  {170,"Hij lijkt het niet erg te vinden dat je zachtjes tegen hem aanduwt."},
  {172,"Je aanraking heeft geen effect."},
  {173,"Dat heeft geen enkel effect."},
  {175,"Dat heeft geen enkel effect."},
  {176,"Daarmee spelen heeft niet veel zin!"},
  {178,"Je speelt er een tijdje mee. Er gebeurt niets bijzonders."},
  {179,"Ik zie hier geen $noun$."},
  {180,"Er gebeurt niets bijzonders."},
  {181,"Er gebeurt niets bijzonders."},
  {188,"Je vuurt een schot in de lucht."},
  {189,"$object$ lijkt niet erg te willen meewerken."},
  {191,"Niet alles tegelijk graag!"},
  {200,"Dat blijkt niet mogelijk."},
  {201,"Dat blijkt niet mogelijk."},
  {202,"Sorry, maar er is geen beweging in te krijgen."},
  {203,"Sorry, maar dat is niet mogelijk."},
  {204,"$noun$ valt je aan en je kunt je niet verdedigen."},
  {205,"Er is niet genoeg ruimte; het valt er weer uit."},
  {206,"Je moet aangeven wat je wilt aanvallen."},
  {207,"Bij $verb$ hoort dat voorzetsel niet."},
  {208,"Je moet aangeven waarmee."},
  {209,"Dat blijkt niet mogelijk."},
  {210,"Dat blijkt niet mogelijk."},
  {211,"Noem een of ander levend wezen."},
  {212,"Noem een of ander levend wezen."},
  {213,"Je hebt dat niet aan."},
  {214,"Je moet ook een voorzetsel en een object aangeven!"},
  {215,"Sorry, maar er is geen beweging in te krijgen."},
  {217,"Dat blijkt niet mogelijk."},
  {227,"  [Je score is zojuist gestegen]"},
  {239,"Ik zie dat hier helemaal niet."},
  {0,NULL}};

/* The Dutch runtime's own text for standard message msgid, or NULL */
const char *dutch_sysmsg(int msgid)
{
  int i;

  if (msgid==0) return NULL;
  for(i=0;dutch_msg_table[i].s!=NULL;i++)
    if (dutch_msg_table[i].id==msgid) return dutch_msg_table[i].s;
  return NULL;
}

/* Text the runtimes print themselves, outside the standard messages:
   English, and the Dutch runtime's where it has one. */
static const char *const runtime_strs[RS_COUNT][2]={
  /* RS_AS_YOU_WISH */ {"As you wish...","Zoals je wilt..."},
  /* RS_DO_YOU_MEAN */ {"Do you mean","Bedoel je"},
  /* RS_COMMA_OR */    {", or",", of"},
  /* RS_OR */          {" or"," of"},
  /* RS_THE */         {" the "," de "},
  /* RS_YES_OR_NO */   {"Please answer <y>es or <n>o. ",
		        "Antwoord met ja of nee: "},
  /* RS_END_ASK */     {NULL,"Wil je opnieuw beginnen (restart), een situatie "
		        "terughalen (restore) of stoppen (einde)? "}
};

/* The string for id in the game's runtime language.  NULL only for an id
   with no English text (RS_END_ASK: the English question is put together
   from the choices available, agil.c game_end). */
const char *runtime_str(runtime_str_id id)
{
  const char *s=runtime_strs[id][dutch_agt ? 1 : 0];
  return (s!=NULL) ? s : runtime_strs[id][0];
}

/* The Dutch runtime's SCORE.  score and turns come from the caller so
   that the tools, which link this file, need no interpreter state. */
void dutch_print_score(long score, long turns)
{
  char s[160];
  int i,rmcnt,totroom;

  for(rmcnt=totroom=0,i=0;i<=maxroom-first_room;i++)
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

void dutch_split_verbs(char *s)
{
  int len;

  for(;*s!=0;s+=len+(s[len]!=0)) {
    len=strcspn(s,".;");
    dutch_clause(s,len);
  }
}
