USE UserDB;
IF EXISTS (SELECT 1 FROM dbo.CharacterInfo WHERE Name='LocalRankTest') THROW 50180,'Fixture exists',1;
INSERT dbo.CharacterInfo(AccountName,Name,OldHead,Level,Experience,Gold,JobCode,ClanID,ClanPermission,ClanLeaveDate,LastSeenDate,BlessCastleScore,FSP,LastStage,IsOnline,Seasonal,GMLevel,Banned,Title,DialogSkin,LevelUpDate)
SELECT 'localfixture','LocalRankTest',OldHead,51,0,0,4,0,0,ClanLeaveDate,LastSeenDate,0,0,3,0,0,0,0,Title,DialogSkin,GETDATE() FROM dbo.CharacterInfo WHERE ID=84;
IF @@ROWCOUNT<>1 THROW 50181,'Fixture creation failed',1;
DECLARE @id int=SCOPE_IDENTITY();
INSERT dbo.CharacterQuest (QuestID,QuestRewardID,CharacterID,AccountName,CharacterName,StartDate,EndDate,MonsterCount,ItemCount,TimeLeft,Counter)
 VALUES (5041,5041,@id,'localfixture','LocalRankTest',DATEADD(day,-2,GETDATE()),DATEADD(day,-1,GETDATE()),'','',0,1);
CREATE TABLE #s(job int,expiry int,claimed int,fresh int);
INSERT #s EXEC dbo.PTLocalRank3 'localfixture','LocalRankTest',109;
IF NOT EXISTS(SELECT 1 FROM #s WHERE job=4 AND claimed=0 AND fresh=0 AND expiry-DATEDIFF(second,'19700101',SYSUTCDATETIME()) BETWEEN 345595 AND 345605)
 THROW 50182,'Bad five-day deadline',1;
DELETE #s;
UPDATE dbo.CharacterQuest SET EndDate=DATEADD(day,-6,GETDATE()) WHERE CharacterID=@id;
INSERT #s EXEC dbo.PTLocalRank3 'localfixture','LocalRankTest',87;
IF NOT EXISTS(SELECT 1 FROM #s WHERE claimed=0) THROW 50183,'Wrong master accepted',1;
DELETE #s;
INSERT #s EXEC dbo.PTLocalRank3 'localfixture','LocalRankTest',109;
INSERT #s EXEC dbo.PTLocalRank3 'localfixture','LocalRankTest',109;
IF (SELECT SUM(fresh) FROM #s)<>1 OR (SELECT SUM(claimed) FROM #s)<>2 THROW 50184,'Reward duplicated or missing',1;
DELETE #s;
UPDATE dbo.CharacterInfo SET JobCode=10 WHERE ID=@id;
UPDATE dbo.CharacterQuest SET QuestID=5051 WHERE CharacterID=@id;
DELETE dbo.PTLocalRank3Claims WHERE CharacterID=@id;
INSERT #s EXEC dbo.PTLocalRank3 'localfixture','LocalRankTest',87;
IF NOT EXISTS(SELECT 1 FROM #s WHERE job=10 AND fresh=1) THROW 50185,'Morion claim failed',1;
EXEC dbo.PTLocalArchive 'wrongaccount','LocalRankTest';
IF NOT EXISTS(SELECT 1 FROM dbo.CharacterInfo WHERE ID=@id) THROW 50186,'Wrong owner allowed',1;
UPDATE dbo.CharacterInfo SET ClanID=1 WHERE ID=@id;
EXEC dbo.PTLocalArchive 'localfixture','LocalRankTest';
IF NOT EXISTS(SELECT 1 FROM dbo.CharacterInfo WHERE ID=@id) THROW 50187,'Clan guard failed',1;
UPDATE dbo.CharacterInfo SET ClanID=0 WHERE ID=@id;
EXEC dbo.PTLocalArchive 'localfixture','LocalRankTest';
IF EXISTS(SELECT 1 FROM dbo.CharacterInfo WHERE ID=@id) OR NOT EXISTS(SELECT 1 FROM dbo.CharacterInfoDelete WHERE ID=@id AND Name='LocalRankTest' AND LevelUpDate IS NOT NULL)
 THROW 50188,'Archive failed',1;
DROP TABLE #s;
