/*  opcodes.h-- the condition and action tokens of AGiliTy's internal
    metacommand code.

    Each list gives every token in opcode order with its argument types:
    a(name) takes none, b(name,t1) one and c(name,t1,t2) two.  gamedata.c
    expands them into cond_def[], act_def[] and end_def[]; below they give
    the enum names COND_* (from 0), ACT_* (from START_ACT) and the
    command-ending ACT_* (from WIN_ACT).  The argument types are tokens
    gamedata.c defines (n, v, r, i, o, l and AGT_*); the enum ignores them.

    The opcode numbers are those of the "ideal" format the readers translate
    every version into (gamedata.c's FIX_LIST), not any one file format's.
*/

#ifndef AGIL_OPCODES_H
#define AGIL_OPCODES_H

/* A token in a command's code is OP_TOKEN_SPLIT times its operand-type
   bits plus the opcode. */
#define OP_TOKEN_SPLIT 2048
#define OP_CODE(tok) ((tok)%OP_TOKEN_SPLIT)
#define OP_TYPE(tok) ((tok)/OP_TOKEN_SPLIT)

#define AGT_COND_OPS(a,b,c) \
  b(AtLocation,r),b(AtLocationGT,n), b(AtLocationLT,n),                         \
    a(SongPlaying),a(SoundIsOn),a(DirectionOK),b(DirectionIs,AGT_DIR),          \
  c(BetweenRooms,n,n),b(HasVisitedRoom,r),                                      \
    a(EnteredObject),b(TimeGT,n),b(TimeLT,n),                                   \
  a(FirstVisitToRoom),                                                          \
  a(NewLife),                                                                   \
  a(IsCarryingSomething),a(IsCarryingNothing),                                  \
  a(IsWearingSomething),                                                        \
  b(IsCarryingTreasure,n),                                                      \
  a(IsWearingNothing),                                                          \
  b(LoadWeightEquals,n),b(LoadWeightGT,n),b(LoadWeightLT,n),                    \
  b(Present,o),b(IsWearing,o),b(IsCarrying,o),                                  \
  b(IsNowhere,o),b(IsSomewhere,o),                                              \
  b(InRoom,o),c(IsLocated,o|r,l),c(Together,o,o),                               \
  /* IsLocated takes a room as its item too: AGT 1.7's ImmediateLocation        \
     gives 0 for anything not a noun or creature, so IsLocated <room> 0         \
     holds (Adventures in Sherwood's dungeon guards, CMD 278-280). */           \
                                                                                \
  b(IsON,o),b(IsOFF,o),                                                         \
  b(IsGroupMember,AGT_CREAT),                                                   \
  b(IsOpen,o),b(IsClosed,o),b(IsLocked,o),b(IsUnLocked,o),                      \
  b(IsEdible,o),b(IsDrinkable,o),b(IsPoisonous,o),                              \
  b(IsMovable,o),                                                               \
  a(NOUNPresent),a(NOUNIsWearing),a(NOUNIsCarrying),                            \
  a(NOUNIsNowhere),a(NOUNIsSomewhere),                                          \
  a(NOUNInRoom),b(NOUNIsLocated,l),                                             \
  a(NOUNIsOn),a(NOUNIsOff),                                                     \
  a(NOUNIsOpen),a(NOUNIsClosed),a(NOUNIsLocked),a(NOUNIsUnLocked),              \
  a(NOUNIsEdible),a(NOUNIsDrinkable),a(NOUNIsPoisonous),                        \
  a(NOUNIsMovable),                                                             \
  b(NOUNpointsEquals,n),b(NOUNpointsGT,n),b(NOUNpointsLT,n),                    \
  b(NOUNweightEquals,n),b(NOUNweightGT,n),b(NOUNweightLT,n),                    \
  a(LightPresent),a(RoomNeedsLight),                                            \
  b(FlagON,AGT_FLAG),b(FlagOFF,AGT_FLAG),                                       \
  b(RoomFlagOn,AGT_ROOMFLAG),b(Room_PixHere,AGT_PIX),                           \
  b(RoomFlagOff,AGT_ROOMFLAG),                                                  \
  b(ScoreEquals,n),b(ScoreGT,n),b(ScoreLT,n),                                   \
  b(NumberEquals,n),b(NumberGT,n),b(NumberLT,n),                                \
  a(AnswerIsCorrect),a(AnswerIsWrong),                                          \
  b(TurnsEquals,n),b(TurnsGT,n),b(TurnsLT,n),                                   \
  c(CounterEquals,AGT_CNT,n),c(CounterGT,AGT_CNT,n),c(CounterLT,AGT_CNT,n),     \
  c(VariableEquals,v|n,n),c(VariableGT,v|n,n),c(VariableLT,v|n,n),              \
  c(CompareVariables,v,v),c(VariableChance,v|n,n),                              \
  a(NamePresent),b(NameIsNumber,o|AGT_NONE),      /* QQ:Not sure about these */ \
  b(NOUNIsNumber,o|AGT_NONE),b(ObjectIsNumber,o|AGT_NONE),                      \
  b(SomethingInside,r|o|AGT_SELF),                                              \
  b(Chance,n),                                                                  \
  a(PromptForYES),a(PromptForNO),                                               \
  a(VerbIsDirection),                                                           \
  a(NOUNIsCreature),                                                            \
  a(NOUNIsMan),a(NOUNIsWoman),a(NOUNIsThing),                                   \
  a(OBJECTIsMan),a(OBJECTIsWoman),a(OBJECTIsThing),                             \
  a(ObjectIsCreature),                                                          \
  a(ObjectPresent),                                                             \
  a(NOT),a(OR),                                                                 \
  a(BeforeCommand),a(AfterCommand),     /* 110,111 */                           \
  b(HourEquals,n),b(HourGT,n),b(HourLT,n),                                      \
  b(MinuteEq,n),b(MinuteGT,n),b(MinuteLT,n),                                    \
  a(IsAM),                                                                      \
                                                                                \
  a(OnDisambig),                                                                \
  b(IsHostile,o), a(HostilePresent),                                            \
  a(NameWasPresent), a(OncePerTurn),                                            \
  c(IsClass,r|o,AGT_NONE|r|o),                                                  \
  c(AttrOn,r|o,AGT_ATTR),                                                       \
  a(NumericNOUN),a(NumericOBJECT),                                              \
  c(Equal,n,n),c(GT,n,n),c(LT,n,n),c(GE,n,n),c(LE,n,n),                         \
  c(CaseCompareStrings,AGT_STR,AGT_STR), c(CaseStringBefore,AGT_STR,AGT_STR),   \
    c(CaseStringAfter,AGT_STR,AGT_STR),                                         \
  c(CompareStrings,AGT_STR,AGT_STR), c(StringBefore,AGT_STR,AGT_STR),           \
    c(StringAfter,AGT_STR,AGT_STR),                                             \
  c(StringIsAnswer,AGT_STR,AGT_QUEST),                                          \
  b(HasSeen,r|o),                                                               \
  c(ObjFlagON,r|o,AGT_OBJFLAG),                                                 \
  c(ObjFlagOFF,r|o,AGT_OBJFLAG),                                                \
  c(CanGo,r|o|AGT_SELF,AGT_DIR)                                                 \

#define AGT_ACT_OPS(a,b,c) \
b(GoToRoom,r),c(GoToRandomRoom,r,r),                                            \
  b(MakeVarRoomNum,v),b(MakeVarNounNum,v),b(MakeVarObjectNum,v),                \
  b(GoToVariableRoom,v|r),c(SendToVariableRoom,o,v|l),                          \
  b(GetVariableIt,v|o),b(PrintVariableMessage,v|AGT_MSG),                       \
  b(GetIt,o),b(WearIt,o),b(DropIt,o),b(RemoveIt,o),                             \
  b(LoadFont,AGT_FONT),b(ShowPicture,AGT_PIC),c(ChangePicture,AGT_PIC,AGT_PIC), \
  b(IfYShowPicture,AGT_PIC),                                                    \
  b(ShowRoom_Pix,AGT_PIX),b(IfYShowRoom_Pix,AGT_PIX),                           \
  b(PlaySong,AGT_SONG),c(PlayRandom,n,n),b(RepeatSong,AGT_SONG),                \
  a(EndRepeatSong),a(StopSong),a(SuspendSong),a(ResumeSong),                    \
  b(ToggleMovable,i),c(ChangeDescr,r|o,AGT_MSG),c(ChangePoints,r|o,n),          \
  a(DestroyOBJECT),b(GetString,AGT_STR),                                        \
  b(GetVariable,v),b(SetVariableToTime,v),b(SetTimeToVariable,v|n),             \
  b(SetTime,n),b(AddToTime,n),b(SetDeltaTime,n),                                \
  b(DoSubroutine,AGT_SUB),a(Return),                                            \
  a(GetNOUN),a(WearNOUN),a(DropNOUN),a(RemoveNOUN),                             \
  a(DropEverything),a(RemoveEverything),a(KillPlayer),                          \
  b(PutInCurrentRoom,o),c(SendToRoom,o,l),                                      \
  c(RePosition,o,l),                                                            \
  a(PutNOUNInCurrentRoom),b(SendNOUNToRoom,l),                                  \
  b(SendAllToRoom,l),c(SendTreasuresToRoom,l,n),                                \
  c(RelocateAll,l,l),                                                           \
  b(Destroy,o),a(DestroyNOUN),                                                  \
  c(SwapLocations,o,o|AGT_NONE),c(SendToItem,o,o),b(SendNOUNtoItem,o),          \
  b(AddToGroup,AGT_CREAT),b(RemoveFromGroup,AGT_CREAT),b(MoveTheGroup,l),       \
  a(RedirectTo),                                                                \
  c(RandomMessage,AGT_MSG,AGT_MSG), b(ShowContents,r|o|AGT_SELF|AGT_WORN),      \
  b(OpenIt,i),b(CloseIt,i),b(LockIt,i),b(UnlockIt,i),                           \
  a(OpenNOUN),a(CloseNOUN),a(LockNOUN),a(UnlockNOUN),                           \
  a(ShowScore),b(PlusScore,n),b(MinusScore,n),                                  \
  a(ShowInventory),a(WaitForReturn),a(TimePasses),                              \
  b(Delay,n),                                                                   \
  a(ClearScreen),                                                               \
  b(DescribeThing,r|o),a(LookAtRoom),                                           \
  b(PrintMessage,AGT_MSG),a(BlankLine),c(Tone,n,n),                             \
  c(GetNumberInput,n,n),b(AskQuestion,AGT_QUEST),                               \
  c(ChangePassageway,AGT_DIR,AGT_EXIT),                                         \
  b(TurnFlagOn,AGT_FLAG),b(TurnFlagOff,AGT_FLAG),b(ToggleFlag,AGT_FLAG),        \
  b(TurnRoomFlagOn,AGT_ROOMFLAG),b(TurnRoomFlagOff,AGT_ROOMFLAG),               \
  b(ToggleRoomFlag,AGT_ROOMFLAG),                                               \
  b(TurnCounterOn,AGT_CNT),b(TurnCounterOff,AGT_CNT),                           \
  c(SetVariableTo,v,n),c(AddToVariable,v|n,n),c(SubtractFromVariable,v|n,n),    \
  c(AddVariables,v,v),c(SubtractVariables,v,v),                                 \
  c(RandomVariable,v,n),                                                        \
  b(NounToVariable,v),b(ObjectToVariable,v),                                    \
  b(Quote,AGT_MSG),                                                             \
  b(TimePlus,n),b(TimeMinus,n),b(SetHour,n),b(SetMinute,n),                     \
  b(TimePlusVariable,v|n),b(TimeMinusVariable,v|n),                             \
  b(SetHourToVariable,v|n),b(SetMinutesToVariable,v|n),                         \
                                                                                \
  b(SubtractFromTime,n), b(SetDisambigPriority,n),                              \
  b(SetVariableToDeltaTime,v),b(ChangeStatus,n),                                \
  c(MultiplyVariable,v|n,n),c(DivideVariable,v|n,n),                            \
  c(ComputeRemainder,v|n,n),                                                    \
  a(WaitForKey),                                                                \
  b(SetHE,o),b(SetSHE,o),b(SetIT,o),b(SetTHEY,o),                               \
  b(PrintMessageNoNL,AGT_MSG),                                                  \
  b(StandardMessage,AGT_ERR),                                                   \
  b(FailMessage,AGT_MSG), b(FailStdMessage,AGT_ERR),                            \
  c(ErrMessage,n,AGT_MSG),  c(ErrStdMessage,n,AGT_ERR),                         \
  a(AND),                                                                       \
  c(SetClass,r|o,AGT_NONE|r|o),                                                 \
  c(SetVariableToClass,v,r|o),                                                  \
  b(PushStack,n), b(PopStack,v),                                                \
  a(AddStack),a(SubStack),a(MultStack),a(DivStack),a(ModStack),                 \
  a(DupStack),a(DiscardStack),                                                  \
  b(SetVariableToInput,v),                                                      \
  c(TurnAttrOn,r|o,AGT_ATTR), c(TurnAttrOff,r|o,AGT_ATTR),                      \
  c(PushProp,r|o,AGT_PROP), c(PopProp,r|o,AGT_PROP),                            \
  b(Goto,n), b(OnFailGoto,n),                                                   \
  b(EndDisambig,n),                                                             \
  b(XRedirect,n),                                                               \
  c(CopyString,AGT_STR,AGT_STR),                                                \
  b(UpcaseString,AGT_STR), b(DowncaseString,AGT_STR),                           \
  c(TurnObjFlagON,r|o,AGT_OBJFLAG), c(TurnObjFlagOFF,r|o,AGT_OBJFLAG),          \
  c(ToggleObjFlag,r|o,AGT_OBJFLAG),                                             \
  c(PushObjProp,r|o,AGT_OBJPROP),                                               \
  c(PopObjProp,r|o,AGT_OBJPROP),                                                \
  c(MoveInDirection,o|AGT_SELF,AGT_DIR)                                         \

#define AGT_END_OPS(a,b,c) \
a(WinGame),a(EndGame),                          \
  a(QuitThisCMD),a(QuitAllCMDs),a(DoneWithTurn) \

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
