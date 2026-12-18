USE UserDB;
IF COL_LENGTH('dbo.CharacterInfoDelete','LevelUpDate') IS NULL
    ALTER TABLE dbo.CharacterInfoDelete ADD LevelUpDate datetime NULL;
IF OBJECT_ID('dbo.PTLocalRank3Claims') IS NULL
    CREATE TABLE dbo.PTLocalRank3Claims (CharacterID int NOT NULL PRIMARY KEY, QuestRecordID int NOT NULL, ClaimedUTC datetime2 NOT NULL DEFAULT SYSUTCDATETIME());
GO
CREATE OR ALTER PROCEDURE dbo.PTLocalRank3
 @account varchar(32), @character varchar(32), @npc int
AS
BEGIN
 SET NOCOUNT ON;
 SET XACT_ABORT ON;
 DECLARE @cid int, @rowid int, @job int, @expiry int, @fresh int=0;
 SELECT TOP (1) @cid=c.ID,@rowid=q.ID,@job=c.JobCode,
   @expiry=DATEDIFF(second,CONVERT(datetime2,'19700101'),CONVERT(datetime2,SWITCHOFFSET(q.EndDate AT TIME ZONE 'GMT Standard Time','+00:00')))+432000
 FROM dbo.CharacterInfo c JOIN dbo.CharacterQuest q ON q.CharacterID=c.ID
 WHERE c.AccountName=@account AND c.Name=@character AND q.EndDate IS NOT NULL
 AND ((q.QuestID=5041 AND c.JobCode IN (1,2,3,4,9)) OR (q.QuestID=5051 AND c.JobCode IN (5,6,7,8,10)))
 ORDER BY q.EndDate DESC;
 IF @cid IS NULL BEGIN SELECT 0,0,0,0; RETURN; END;
 IF @expiry<=DATEDIFF(second,'19700101',SYSUTCDATETIME())
   AND @npc=CASE WHEN @job IN (1,2,3,4,9) THEN 109 ELSE 87 END
 BEGIN
    BEGIN TRANSACTION;
    IF NOT EXISTS(SELECT 1 FROM dbo.PTLocalRank3Claims WITH(UPDLOCK,HOLDLOCK) WHERE CharacterID=@cid)
    BEGIN
      INSERT dbo.PTLocalRank3Claims(CharacterID,QuestRecordID) VALUES(@cid,@rowid);
      SET @fresh=1;
    END;
    COMMIT;
 END;
 SELECT @job,@expiry,CASE WHEN EXISTS(SELECT 1 FROM dbo.PTLocalRank3Claims WHERE CharacterID=@cid) THEN 1 ELSE 0 END,@fresh;
END
GO
CREATE OR ALTER PROCEDURE dbo.PTLocalArchive
 @account varchar(32), @character varchar(32)
AS
BEGIN
 SET NOCOUNT ON;
 SET XACT_ABORT ON;

 DECLARE @id int;
 SELECT @id=ID FROM dbo.CharacterInfo WITH(UPDLOCK,HOLDLOCK)
 WHERE AccountName=@account AND Name=@character AND ISNULL(ClanID,0)=0 AND ISNULL(ClanPermission,0)=0;
 IF @@TRANCOUNT=0 THROW 50101,'Archive requires a transaction',1;
 IF @id IS NULL RETURN;
 INSERT dbo.CharacterInfoDelete(ID,AccountName,Name,OldHead,Level,Experience,Gold,JobCode,ClanID,ClanPermission,ClanLeaveDate,LastSeenDate,BlessCastleScore,FSP,LastStage,IsOnline,Seasonal,GMLevel,Banned,Title,DialogSkin,LevelUpDate)
 SELECT ID,AccountName,Name,OldHead,Level,Experience,Gold,JobCode,ClanID,ClanPermission,ClanLeaveDate,LastSeenDate,BlessCastleScore,FSP,LastStage,IsOnline,Seasonal,GMLevel,Banned,Title,DialogSkin,LevelUpDate
 FROM dbo.CharacterInfo WHERE ID=@id AND AccountName=@account AND Name=@character;
 IF @@ROWCOUNT<>1 THROW 50102,'Archive failed',1;
 DELETE dbo.CharacterInfo WHERE ID=@id AND Name=@character AND AccountName=@account;
 IF @@ROWCOUNT<>1 THROW 50103,'Character changed',1;
 DELETE dbo.CharacterItemTimer WHERE CharacterID=@id AND CharacterName=@character;
 SELECT @id;
END
GO
USE GameDB;
UPDATE dbo.NPCList SET SkillQuests=0 WHERE ID IN (87,109) AND EventType=10;
IF @@ROWCOUNT<>2 THROW 50104,'Unexpected Skill Masters',1;
UPDATE dbo.QuestList SET ConclusionText='Tier 3 unlocked! Your weapon and class ring last five days. Then return to your Skill Master for a permanent 15 HP.' WHERE ID IN (5041,5051);
IF @@ROWCOUNT<>2 THROW 50105,'Missing Tier 3 quests',1;


