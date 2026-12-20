-- Run in GameDB, in the installer's transaction. The existing completion IDs remain canonical.
IF DB_NAME() <> 'GameDB' OR @@TRANCOUNT = 0 THROW 51000,'Expected a GameDB transaction',1;
IF (SELECT COUNT(*) FROM dbo.QuestList WHERE ID IN (5060,5070) AND MinLevel=60 AND MonsterID='0')<>2
    THROW 51001,'Unexpected existing Tier 4 definitions',1;
IF EXISTS (SELECT 1 FROM dbo.QuestList WHERE (ID BETWEEN 14600 AND 14647 OR ID IN (5063,5073)))
    THROW 51002,'Tier 4 stage ID already used',1;
IF EXISTS (SELECT 1 FROM dbo.QuestRewardList WHERE (QuestID BETWEEN 14600 AND 14647 OR QuestID IN (5063,5073)))
    THROW 51003,'Tier 4 reward ID already used',1;

-- The installed classic client has two possible targets per hunt for each five-level band.
DECLARE @targets TABLE(slot int,firstMonster int,secondMonster int);
INSERT @targets VALUES (0,7,26),(1,16,27),(2,3,28),(3,17,29),(4,18,30),(5,19,31),
                       (6,20,32),(7,21,33),(8,22,34),(9,23,35),(10,24,36),(11,25,37);
DECLARE @stages TABLE (base int,stage int,id int,npc int,classes varchar(32),prior int,
   nextID int,monster int,quantity int,name varchar(64),instructions varchar(512));
INSERT @stages
SELECT q.ID,h.stage,k.id,q.NPCID,q.ClassRestriction,CONVERT(int,q.RequiredQuestIDs),
    CASE h.stage WHEN 1 THEN k.id+1 ELSE q.ID+3 END,h.monster,k.quantity,
    CONCAT('Tier 4 - ',CASE h.stage WHEN 1 THEN 'First hunt' ELSE 'Second hunt' END),
    CONCAT('Defeat ',k.quantity,' ',m.Name,' and report to your Skill Master within 70 minutes.')
FROM dbo.QuestList q CROSS JOIN @targets t
CROSS APPLY (VALUES(1,t.firstMonster),(2,t.secondMonster)) h(stage,monster)
CROSS APPLY (VALUES(14600+(q.ID-5060)/10*24+t.slot*2+h.stage-1,CASE WHEN t.slot<8 THEN 25 ELSE 15 END)) k(id,quantity)
JOIN dbo.MonsterList m ON m.MonsterID=h.monster WHERE q.ID IN (5060,5070);
IF @@ROWCOUNT<>48 THROW 51005,'Unexpected hunt targets',1;
INSERT @stages SELECT ID,3,ID+3,NPCID,ClassRestriction,CONVERT(int,RequiredQuestIDs),ID,NULL,1,'Tier 4 - Royal Amulet',
    'Ask your Skill Master which monster carries the Royal Amulet. Bring the amulet back for one arena attempt.'
FROM dbo.QuestList WHERE ID IN (5060,5070);

INSERT dbo.QuestList (ID,Name,ShortDescription,Description,ProgressText,ConclusionText,Party,Multiple,PVP,MinLevel,MaxLevel,MaxDuration,DurationType,WaitTime,MapID,MonsterID,RequiredItems,QuestType,RequiredQuestIDs,NPCID,ProgressNPCID,ConclusionNPCID,AutoStartQuestID,ClassRestriction,AreaType,QuestBookName,MainQuestID,QuestBookGroupRank)
SELECT id,name,instructions,instructions,instructions,
  CASE stage WHEN 1 THEN 'Your first hunt is complete. Speak to me for the second hunt.' WHEN 2 THEN 'Your second hunt is complete. Bring me a Royal Amulet for the arena.' ELSE 'Your Royal Amulet pays for one attempt. Accept the duel and speak to me when ready.' END,
  0,CASE WHEN stage=3 THEN 1 ELSE 0 END,0,60,150,CASE WHEN stage<3 THEN 4200 ELSE 0 END,CASE WHEN stage<3 THEN 1 ELSE 0 END,0,'-1',
  CONVERT(varchar(8),monster),CASE WHEN stage=3 THEN 'qt113' END,CASE WHEN stage=3 THEN 7 ELSE 1 END,prior,npc,npc,npc,
  nextID,classes,0,name,0,stage
FROM @stages;

INSERT dbo.QuestRewardList(QuestID,Name,MonsterQuantities,RequiredDropQuantities,EXPReward,EXPPotBonus,EXPLevelDifference,ItemRewardSelect,ASMQuestBit)
SELECT id,name,CASE WHEN stage<3 THEN CONVERT(varchar(4),quantity) END,CASE WHEN stage=3 THEN '1' END,0,0,0,0,0 FROM @stages;

UPDATE dbo.QuestList SET Name='Tier 4 - Master duel',QuestBookName='Tier 4 - Master duel',
 ShortDescription='Hand in a Royal Amulet and speak to your Skill Master to enter the arena.',
 Description='Speak to your Skill Master with a paid arena entry. Defeat your own master, then return to claim Tier 4. Each new attempt costs another Royal Amulet.',
 ProgressText='Defeat your own master in the arena. Return another Royal Amulet if you need a new attempt.',
 ConclusionText='You defeated your Skill Master. You have earned Tier 4.',
 MonsterID=CASE ID WHEN 5060 THEN '1197' ELSE '1196' END,
 MapID='32',MaxDuration=0,DurationType=0,Multiple=1
WHERE ID IN (5060,5070);
UPDATE dbo.QuestRewardList SET MonsterQuantities='1' WHERE QuestID IN (5060,5070) AND ExtraRewardType='12' AND ExtraRewardValues='3';
IF @@ROWCOUNT<>2 THROW 51004,'Unexpected rank reward',1;
-- Transfer unfinished hunts to the new first stage. The old wildcard progress cannot identify named targets.
UPDATE c SET QuestID=s.id,QuestRewardID=s.id,MonsterCount='0',ItemCount='',StartDate=GETDATE(),TimeLeft=4200
FROM UserDB.dbo.CharacterQuest c JOIN UserDB.dbo.CharacterInfo ch ON ch.ID=c.CharacterID
JOIN @stages s ON s.base=c.QuestID AND s.stage=1 AND s.id=14600+(c.QuestID-5060)/10*24+
   (CASE WHEN ch.Level>=85 THEN 5 WHEN ch.Level<60 THEN 0 ELSE (ch.Level-60)/5 END)*4+(ch.ID%2)*2
WHERE c.EndDate IS NULL;
IF EXISTS(SELECT 1 FROM UserDB.dbo.CharacterQuest WHERE QuestID IN(5060,5070) AND EndDate IS NULL)
    THROW 51006,'Unable to transfer active hunt',1;

CREATE TABLE UserDB.dbo.Tier4ArenaEntry(
 CharacterID int NOT NULL PRIMARY KEY, QuestID int NOT NULL, AmuletRecord int NOT NULL, AmuletHandIn datetime NOT NULL,
 Won bit NOT NULL DEFAULT 0);
