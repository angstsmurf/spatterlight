/*  opcodes.h-- the condition and action tokens of AGiliTy's internal
    metacommand code.

    Each list gives every token in opcode order with its argument types:
    a(name) takes none, b(name,t1) one and c(name,t1,t2) two.  gamedata.c
    expands them into cond_def[], act_def[] and end_def[]; below they give
    the enum names COND_* (from 0), ACT_* (from START_ACT) and the
    command-ending ACT_* (from WIN_ACT).  The argument types are tokens
    gamedata.c defines (OPT_* and AGT_*); the enum ignores them.

    The opcode numbers are those of the "ideal" format the readers translate
    every version into (agtread.c's FIX_LIST), not any one file format's.
*/

#ifndef AGIL_OPCODES_H
#define AGIL_OPCODES_H

/* A token in a command's code is OP_TOKEN_SPLIT times its operand-type
   bits plus the opcode. */
#define OP_TOKEN_SPLIT 2048
#define OP_CODE(tok) ((tok)%OP_TOKEN_SPLIT)
#define OP_TYPE(tok) ((tok)/OP_TOKEN_SPLIT)

#define AGT_COND_OPS(a,b,c) \
  b(AtLocation,OPT_ROOM),b(AtLocationGT,OPT_NUM), b(AtLocationLT,OPT_NUM),    \
    a(SongPlaying),a(SoundIsOn),a(DirectionOK),b(DirectionIs,AGT_DIR),        \
  c(BetweenRooms,OPT_NUM,OPT_NUM),b(HasVisitedRoom,OPT_ROOM),                 \
    a(EnteredObject),b(TimeGT,OPT_NUM),b(TimeLT,OPT_NUM),                     \
  a(FirstVisitToRoom),                                                        \
  a(NewLife),                                                                 \
  a(IsCarryingSomething),a(IsCarryingNothing),                                \
  a(IsWearingSomething),                                                      \
  b(IsCarryingTreasure,OPT_NUM),                                              \
  a(IsWearingNothing),                                                        \
  b(LoadWeightEquals,OPT_NUM),b(LoadWeightGT,OPT_NUM),b(LoadWeightLT,OPT_NUM),\
  b(Present,OPT_OBJ),b(IsWearing,OPT_OBJ),b(IsCarrying,OPT_OBJ),              \
  b(IsNowhere,OPT_OBJ),b(IsSomewhere,OPT_OBJ),                                \
  b(InRoom,OPT_OBJ),c(IsLocated,OPT_OBJ|OPT_ROOM,OPT_LOC),c(Together,OPT_OBJ,OPT_OBJ),\
  /* IsLocated takes a room as its item too: AGT 1.7's ImmediateLocation      \
     gives 0 for anything not a noun or creature, so IsLocated <room> 0       \
     holds (Adventures in Sherwood's dungeon guards, CMD 278-280). */         \
                                                                              \
  b(IsON,OPT_OBJ),b(IsOFF,OPT_OBJ),                                           \
  b(IsGroupMember,AGT_CREAT),                                                 \
  b(IsOpen,OPT_OBJ),b(IsClosed,OPT_OBJ),b(IsLocked,OPT_OBJ),b(IsUnLocked,OPT_OBJ),\
  b(IsEdible,OPT_OBJ),b(IsDrinkable,OPT_OBJ),b(IsPoisonous,OPT_OBJ),          \
  b(IsMovable,OPT_OBJ),                                                       \
  a(NOUNPresent),a(NOUNIsWearing),a(NOUNIsCarrying),                          \
  a(NOUNIsNowhere),a(NOUNIsSomewhere),                                        \
  a(NOUNInRoom),b(NOUNIsLocated,OPT_LOC),                                     \
  a(NOUNIsOn),a(NOUNIsOff),                                                   \
  a(NOUNIsOpen),a(NOUNIsClosed),a(NOUNIsLocked),a(NOUNIsUnLocked),            \
  a(NOUNIsEdible),a(NOUNIsDrinkable),a(NOUNIsPoisonous),                      \
  a(NOUNIsMovable),                                                           \
  b(NOUNpointsEquals,OPT_NUM),b(NOUNpointsGT,OPT_NUM),b(NOUNpointsLT,OPT_NUM),\
  b(NOUNweightEquals,OPT_NUM),b(NOUNweightGT,OPT_NUM),b(NOUNweightLT,OPT_NUM),\
  a(LightPresent),a(RoomNeedsLight),                                          \
  b(FlagON,AGT_FLAG),b(FlagOFF,AGT_FLAG),                                     \
  b(RoomFlagOn,AGT_ROOMFLAG),b(Room_PixHere,AGT_PIX),                         \
  b(RoomFlagOff,AGT_ROOMFLAG),                                                \
  b(ScoreEquals,OPT_NUM),b(ScoreGT,OPT_NUM),b(ScoreLT,OPT_NUM),               \
  b(NumberEquals,OPT_NUM),b(NumberGT,OPT_NUM),b(NumberLT,OPT_NUM),            \
  a(AnswerIsCorrect),a(AnswerIsWrong),                                        \
  b(TurnsEquals,OPT_NUM),b(TurnsGT,OPT_NUM),b(TurnsLT,OPT_NUM),               \
  c(CounterEquals,AGT_CNT,OPT_NUM),c(CounterGT,AGT_CNT,OPT_NUM),c(CounterLT,AGT_CNT,OPT_NUM),\
  c(VariableEquals,OPT_VAR|OPT_NUM,OPT_NUM),c(VariableGT,OPT_VAR|OPT_NUM,OPT_NUM),c(VariableLT,OPT_VAR|OPT_NUM,OPT_NUM),\
  c(CompareVariables,OPT_VAR,OPT_VAR),c(VariableChance,OPT_VAR|OPT_NUM,OPT_NUM),\
  a(NamePresent),b(NameIsNumber,OPT_OBJ|AGT_NONE),      /* QQ:Not sure about these */\
  b(NOUNIsNumber,OPT_OBJ|AGT_NONE),b(ObjectIsNumber,OPT_OBJ|AGT_NONE),        \
  b(SomethingInside,OPT_ROOM|OPT_OBJ|AGT_SELF),                               \
  b(Chance,OPT_NUM),                                                          \
  a(PromptForYES),a(PromptForNO),                                             \
  a(VerbIsDirection),                                                         \
  a(NOUNIsCreature),                                                          \
  a(NOUNIsMan),a(NOUNIsWoman),a(NOUNIsThing),                                 \
  a(OBJECTIsMan),a(OBJECTIsWoman),a(OBJECTIsThing),                           \
  a(ObjectIsCreature),                                                        \
  a(ObjectPresent),                                                           \
  a(NOT),a(OR),                                                               \
  a(BeforeCommand),a(AfterCommand),     /* 110,111 */                         \
  b(HourEquals,OPT_NUM),b(HourGT,OPT_NUM),b(HourLT,OPT_NUM),                  \
  b(MinuteEq,OPT_NUM),b(MinuteGT,OPT_NUM),b(MinuteLT,OPT_NUM),                \
  a(IsAM),                                                                    \
                                                                              \
  a(OnDisambig),                                                              \
  b(IsHostile,OPT_OBJ), a(HostilePresent),                                    \
  a(NameWasPresent), a(OncePerTurn),                                          \
  c(IsClass,OPT_ROOM|OPT_OBJ,AGT_NONE|OPT_ROOM|OPT_OBJ),                      \
  c(AttrOn,OPT_ROOM|OPT_OBJ,AGT_ATTR),                                        \
  a(NumericNOUN),a(NumericOBJECT),                                            \
  c(Equal,OPT_NUM,OPT_NUM),c(GT,OPT_NUM,OPT_NUM),c(LT,OPT_NUM,OPT_NUM),c(GE,OPT_NUM,OPT_NUM),c(LE,OPT_NUM,OPT_NUM),\
  c(CaseCompareStrings,AGT_STR,AGT_STR), c(CaseStringBefore,AGT_STR,AGT_STR), \
    c(CaseStringAfter,AGT_STR,AGT_STR),                                       \
  c(CompareStrings,AGT_STR,AGT_STR), c(StringBefore,AGT_STR,AGT_STR),         \
    c(StringAfter,AGT_STR,AGT_STR),                                           \
  c(StringIsAnswer,AGT_STR,AGT_QUEST),                                        \
  b(HasSeen,OPT_ROOM|OPT_OBJ),                                                \
  c(ObjFlagON,OPT_ROOM|OPT_OBJ,AGT_OBJFLAG),                                  \
  c(ObjFlagOFF,OPT_ROOM|OPT_OBJ,AGT_OBJFLAG),                                 \
  c(CanGo,OPT_ROOM|OPT_OBJ|AGT_SELF,AGT_DIR)                                  \

#define AGT_ACT_OPS(a,b,c) \
b(GoToRoom,OPT_ROOM),c(GoToRandomRoom,OPT_ROOM,OPT_ROOM),                     \
  b(MakeVarRoomNum,OPT_VAR),b(MakeVarNounNum,OPT_VAR),b(MakeVarObjectNum,OPT_VAR),\
  b(GoToVariableRoom,OPT_VAR|OPT_ROOM),c(SendToVariableRoom,OPT_OBJ,OPT_VAR|OPT_LOC),\
  b(GetVariableIt,OPT_VAR|OPT_OBJ),b(PrintVariableMessage,OPT_VAR|AGT_MSG),   \
  b(GetIt,OPT_OBJ),b(WearIt,OPT_OBJ),b(DropIt,OPT_OBJ),b(RemoveIt,OPT_OBJ),   \
  b(LoadFont,AGT_FONT),b(ShowPicture,AGT_PIC),c(ChangePicture,AGT_PIC,AGT_PIC),\
  b(IfYShowPicture,AGT_PIC),                                                  \
  b(ShowRoom_Pix,AGT_PIX),b(IfYShowRoom_Pix,AGT_PIX),                         \
  b(PlaySong,AGT_SONG),c(PlayRandom,OPT_NUM,OPT_NUM),b(RepeatSong,AGT_SONG),  \
  a(EndRepeatSong),a(StopSong),a(SuspendSong),a(ResumeSong),                  \
  b(ToggleMovable,OPT_ITEM),c(ChangeDescr,OPT_ROOM|OPT_OBJ,AGT_MSG),c(ChangePoints,OPT_ROOM|OPT_OBJ,OPT_NUM),\
  a(DestroyOBJECT),b(GetString,AGT_STR),                                      \
  b(GetVariable,OPT_VAR),b(SetVariableToTime,OPT_VAR),b(SetTimeToVariable,OPT_VAR|OPT_NUM),\
  b(SetTime,OPT_NUM),b(AddToTime,OPT_NUM),b(SetDeltaTime,OPT_NUM),            \
  b(DoSubroutine,AGT_SUB),a(Return),                                          \
  a(GetNOUN),a(WearNOUN),a(DropNOUN),a(RemoveNOUN),                           \
  a(DropEverything),a(RemoveEverything),a(KillPlayer),                        \
  b(PutInCurrentRoom,OPT_OBJ),c(SendToRoom,OPT_OBJ,OPT_LOC),                  \
  c(RePosition,OPT_OBJ,OPT_LOC),                                              \
  a(PutNOUNInCurrentRoom),b(SendNOUNToRoom,OPT_LOC),                          \
  b(SendAllToRoom,OPT_LOC),c(SendTreasuresToRoom,OPT_LOC,OPT_NUM),            \
  c(RelocateAll,OPT_LOC,OPT_LOC),                                             \
  b(Destroy,OPT_OBJ),a(DestroyNOUN),                                          \
  c(SwapLocations,OPT_OBJ,OPT_OBJ|AGT_NONE),c(SendToItem,OPT_OBJ,OPT_OBJ),b(SendNOUNtoItem,OPT_OBJ),\
  b(AddToGroup,AGT_CREAT),b(RemoveFromGroup,AGT_CREAT),b(MoveTheGroup,OPT_LOC),\
  a(RedirectTo),                                                              \
  c(RandomMessage,AGT_MSG,AGT_MSG), b(ShowContents,OPT_ROOM|OPT_OBJ|AGT_SELF|AGT_WORN),\
  b(OpenIt,OPT_ITEM),b(CloseIt,OPT_ITEM),b(LockIt,OPT_ITEM),b(UnlockIt,OPT_ITEM),\
  a(OpenNOUN),a(CloseNOUN),a(LockNOUN),a(UnlockNOUN),                         \
  a(ShowScore),b(PlusScore,OPT_NUM),b(MinusScore,OPT_NUM),                    \
  a(ShowInventory),a(WaitForReturn),a(TimePasses),                            \
  b(Delay,OPT_NUM),                                                           \
  a(ClearScreen),                                                             \
  b(DescribeThing,OPT_ROOM|OPT_OBJ),a(LookAtRoom),                            \
  b(PrintMessage,AGT_MSG),a(BlankLine),c(Tone,OPT_NUM,OPT_NUM),               \
  c(GetNumberInput,OPT_NUM,OPT_NUM),b(AskQuestion,AGT_QUEST),                 \
  c(ChangePassageway,AGT_DIR,AGT_EXIT),                                       \
  b(TurnFlagOn,AGT_FLAG),b(TurnFlagOff,AGT_FLAG),b(ToggleFlag,AGT_FLAG),      \
  b(TurnRoomFlagOn,AGT_ROOMFLAG),b(TurnRoomFlagOff,AGT_ROOMFLAG),             \
  b(ToggleRoomFlag,AGT_ROOMFLAG),                                             \
  b(TurnCounterOn,AGT_CNT),b(TurnCounterOff,AGT_CNT),                         \
  c(SetVariableTo,OPT_VAR,OPT_NUM),c(AddToVariable,OPT_VAR|OPT_NUM,OPT_NUM),c(SubtractFromVariable,OPT_VAR|OPT_NUM,OPT_NUM),\
  c(AddVariables,OPT_VAR,OPT_VAR),c(SubtractVariables,OPT_VAR,OPT_VAR),       \
  c(RandomVariable,OPT_VAR,OPT_NUM),                                          \
  b(NounToVariable,OPT_VAR),b(ObjectToVariable,OPT_VAR),                      \
  b(Quote,AGT_MSG),                                                           \
  b(TimePlus,OPT_NUM),b(TimeMinus,OPT_NUM),b(SetHour,OPT_NUM),b(SetMinute,OPT_NUM),\
  b(TimePlusVariable,OPT_VAR|OPT_NUM),b(TimeMinusVariable,OPT_VAR|OPT_NUM),   \
  b(SetHourToVariable,OPT_VAR|OPT_NUM),b(SetMinutesToVariable,OPT_VAR|OPT_NUM),\
                                                                              \
  b(SubtractFromTime,OPT_NUM), b(SetDisambigPriority,OPT_NUM),                \
  b(SetVariableToDeltaTime,OPT_VAR),b(ChangeStatus,OPT_NUM),                  \
  c(MultiplyVariable,OPT_VAR|OPT_NUM,OPT_NUM),c(DivideVariable,OPT_VAR|OPT_NUM,OPT_NUM),\
  c(ComputeRemainder,OPT_VAR|OPT_NUM,OPT_NUM),                                \
  a(WaitForKey),                                                              \
  b(SetHE,OPT_OBJ),b(SetSHE,OPT_OBJ),b(SetIT,OPT_OBJ),b(SetTHEY,OPT_OBJ),     \
  b(PrintMessageNoNL,AGT_MSG),                                                \
  b(StandardMessage,AGT_ERR),                                                 \
  b(FailMessage,AGT_MSG), b(FailStdMessage,AGT_ERR),                          \
  c(ErrMessage,OPT_NUM,AGT_MSG),  c(ErrStdMessage,OPT_NUM,AGT_ERR),           \
  a(AND),                                                                     \
  c(SetClass,OPT_ROOM|OPT_OBJ,AGT_NONE|OPT_ROOM|OPT_OBJ),                     \
  c(SetVariableToClass,OPT_VAR,OPT_ROOM|OPT_OBJ),                             \
  b(PushStack,OPT_NUM), b(PopStack,OPT_VAR),                                  \
  a(AddStack),a(SubStack),a(MultStack),a(DivStack),a(ModStack),               \
  a(DupStack),a(DiscardStack),                                                \
  b(SetVariableToInput,OPT_VAR),                                              \
  c(TurnAttrOn,OPT_ROOM|OPT_OBJ,AGT_ATTR), c(TurnAttrOff,OPT_ROOM|OPT_OBJ,AGT_ATTR),\
  c(PushProp,OPT_ROOM|OPT_OBJ,AGT_PROP), c(PopProp,OPT_ROOM|OPT_OBJ,AGT_PROP),\
  b(Goto,OPT_NUM), b(OnFailGoto,OPT_NUM),                                     \
  b(EndDisambig,OPT_NUM),                                                     \
  b(XRedirect,OPT_NUM),                                                       \
  c(CopyString,AGT_STR,AGT_STR),                                              \
  b(UpcaseString,AGT_STR), b(DowncaseString,AGT_STR),                         \
  c(TurnObjFlagON,OPT_ROOM|OPT_OBJ,AGT_OBJFLAG), c(TurnObjFlagOFF,OPT_ROOM|OPT_OBJ,AGT_OBJFLAG),\
  c(ToggleObjFlag,OPT_ROOM|OPT_OBJ,AGT_OBJFLAG),                              \
  c(PushObjProp,OPT_ROOM|OPT_OBJ,AGT_OBJPROP),                                \
  c(PopObjProp,OPT_ROOM|OPT_OBJ,AGT_OBJPROP),                                 \
  c(MoveInDirection,OPT_OBJ|AGT_SELF,AGT_DIR)                                 \

#define AGT_END_OPS(a,b,c) \
a(WinGame),a(EndGame),                                                        \
  a(QuitThisCMD),a(QuitAllCMDs),a(DoneWithTurn)                               \

#define AGT_OP_ENUM_A(s) COND_##s
#define AGT_OP_ENUM_B(s,t1) COND_##s
#define AGT_OP_ENUM_C(s,t1,t2) COND_##s
typedef enum {
  AGT_COND_OPS(AGT_OP_ENUM_A,AGT_OP_ENUM_B,AGT_OP_ENUM_C)
} cond_op;
#undef AGT_OP_ENUM_A
#undef AGT_OP_ENUM_B
#undef AGT_OP_ENUM_C

#define AGT_OP_ENUM_A(s) ACT_##s
#define AGT_OP_ENUM_B(s,t1) ACT_##s
#define AGT_OP_ENUM_C(s,t1,t2) ACT_##s
typedef enum {
  ACT_BEFORE_FIRST_=START_ACT-1,
  AGT_ACT_OPS(AGT_OP_ENUM_A,AGT_OP_ENUM_B,AGT_OP_ENUM_C),
  ACT_BEFORE_WIN_=WIN_ACT-1,
  AGT_END_OPS(AGT_OP_ENUM_A,AGT_OP_ENUM_B,AGT_OP_ENUM_C)
} act_op;
#undef AGT_OP_ENUM_A
#undef AGT_OP_ENUM_B
#undef AGT_OP_ENUM_C

#endif /* AGIL_OPCODES_H */
