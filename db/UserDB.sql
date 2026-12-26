CREATE TABLE dbo.[CharacterDex] (
    [CharacterID] int NOT NULL,
    [Kind] tinyint NOT NULL,
    [EntryID] int NOT NULL,
    [Amount] int NOT NULL,
    [FoundAt] datetime NOT NULL CONSTRAINT [DF_CharacterDex_FoundAt] DEFAULT (getdate()),
    CONSTRAINT [PK_CharacterDex] PRIMARY KEY CLUSTERED ([CharacterID], [Kind], [EntryID])
);
GO
CREATE TABLE dbo.[CharacterExpDef] (
    [Level] tinyint NOT NULL,
    [ExpRequired] bigint NOT NULL
);
GO
CREATE TABLE dbo.[CharacterInfo] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [Name] varchar(32) NOT NULL,
    [OldHead] varchar(64) NOT NULL,
    [Level] int NOT NULL,
    [Experience] bigint NOT NULL,
    [Gold] int NOT NULL,
    [JobCode] int NOT NULL,
    [ClanID] int NOT NULL,
    [ClanPermission] int NOT NULL,
    [ClanLeaveDate] int NOT NULL,
    [LastSeenDate] datetime NOT NULL,
    [BlessCastleScore] int NOT NULL,
    [FSP] int NOT NULL,
    [LastStage] int NOT NULL,
    [IsOnline] int NOT NULL,
    [Seasonal] int NOT NULL,
    [GMLevel] int NOT NULL,
    [Banned] int NOT NULL,
    [Title] int NULL,
    [DialogSkin] int NULL,
    [LevelUpDate] datetime NULL,
    CONSTRAINT [PK_CharacterInfo] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[CharacterInfoDelete] (
    [ID] int NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [Name] varchar(32) NOT NULL,
    [OldHead] varchar(64) NOT NULL,
    [Level] int NOT NULL,
    [Experience] bigint NOT NULL,
    [Gold] int NOT NULL,
    [JobCode] int NOT NULL,
    [ClanID] int NOT NULL,
    [ClanPermission] int NOT NULL,
    [ClanLeaveDate] int NOT NULL,
    [LastSeenDate] varchar(50) NOT NULL,
    [BlessCastleScore] int NOT NULL,
    [FSP] int NOT NULL,
    [LastStage] int NOT NULL,
    [IsOnline] int NOT NULL,
    [Seasonal] int NOT NULL CONSTRAINT [DF_CharacterInfoDelete_Seasonal] DEFAULT ((0)),
    [GMLevel] int NOT NULL CONSTRAINT [DF_CharacterInfoDelete_GMLevel] DEFAULT ((0)),
    [Banned] int NOT NULL CONSTRAINT [DF_CharacterInfoDelete_Banned] DEFAULT ((0)),
    [Title] int NULL,
    [DialogSkin] int NULL,
    [LevelUpDate] datetime NULL,
    CONSTRAINT [PK_CharacterInfoDelete] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[CharacterItemTimer] (
    [CharacterID] int NOT NULL,
    [CharacterName] varchar(32) NOT NULL,
    [ItemTimerType] int NOT NULL,
    [ItemID] int NOT NULL,
    [TimeLeft] int NOT NULL,
    [TimeTotal] int NOT NULL
);
GO
CREATE TABLE dbo.[CharacterMonsterKillTracker] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [CharacterID] int NOT NULL,
    [MonsterID] int NOT NULL,
    [MonsterName] varchar(32) NOT NULL,
    [KillCount] int NOT NULL,
    CONSTRAINT [PK_CharacterMonsterKillTracker] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[CharacterPvP] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [CharacterName] varchar(32) NOT NULL,
    [Kills] int NOT NULL,
    [Deaths] int NOT NULL,
    [KillStreak] int NOT NULL,
    [TopPvP] int NOT NULL CONSTRAINT [DF_CharacterPvP_TopPvP] DEFAULT ((0)),
    CONSTRAINT [PK_CharacterPvP] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[CharacterQuest] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [QuestID] int NOT NULL,
    [QuestRewardID] int NOT NULL,
    [CharacterID] int NOT NULL CONSTRAINT [DF_CharacterQuest2_CharacterID] DEFAULT ((0)),
    [AccountName] varchar(32) NOT NULL,
    [CharacterName] varchar(32) NOT NULL,
    [StartDate] datetime NOT NULL,
    [EndDate] datetime NULL,
    [MonsterCount] varchar(64) NULL,
    [ItemCount] varchar(64) NULL,
    [TimeLeft] int NOT NULL CONSTRAINT [DF_CharacterQuest2_TimeLeft] DEFAULT ((0)),
    [Counter] int NULL,
    CONSTRAINT [PK_CharacterQuest2] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[CharacterTitleList] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [CharacterID] int NOT NULL,
    [TitleID] int NOT NULL,
    [DateAcquired] datetime NOT NULL,
    CONSTRAINT [PK_CharacterTitleList] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[ClassDef] (
    [ClassID] int NOT NULL,
    [ClassName] varchar(20) NOT NULL,
    CONSTRAINT [PK_ClassDef] PRIMARY KEY CLUSTERED ([ClassID])
);
GO
CREATE TABLE dbo.[FriendRemoval] (
    [RemovalID] int IDENTITY(1,1) NOT NULL,
    [RecipientID] int NOT NULL,
    [FriendID] int NOT NULL,
    [FriendName] varchar(32) NOT NULL,
    CONSTRAINT [PK_FriendRemoval] PRIMARY KEY CLUSTERED ([RemovalID]),
    CONSTRAINT [UQ_FriendRemoval] UNIQUE ([RecipientID], [FriendID]),
    CONSTRAINT [CK_FriendRemoval_DifferentPlayers] CHECK ([RecipientID] <> [FriendID])
);
GO
CREATE TABLE dbo.[ItemBox] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [ItemCode] varchar(32) NOT NULL,
    [Item] varchar(32) NULL,
    [ItemSpec] int NOT NULL,
    [CoinShop] int NOT NULL,
    [HasItem] int NULL,
    [DateReceived] datetime NULL,
    CONSTRAINT [PK_ItemBox] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[NotificationData] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [Message] varchar(100) NOT NULL,
    [Checked] int NOT NULL,
    CONSTRAINT [PK_NotificationData] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[PTLocalRank3Claims] (
    [CharacterID] int NOT NULL,
    [QuestRecordID] int NOT NULL,
    [ClaimedUTC] datetime2(7) NOT NULL CONSTRAINT [DF__PTLocalRa__Claim__3C34F16F] DEFAULT (sysutcdatetime()),
    CONSTRAINT [PK__PTLocalR__757BCA40903435B5] PRIMARY KEY CLUSTERED ([CharacterID])
);
GO
CREATE TABLE dbo.[TitleDef] (
    [TitleID] int NOT NULL,
    [TitleCategory] varchar(16) NOT NULL,
    [SubCategory] varchar(16) NULL,
    [Title] varchar(21) NOT NULL,
    [TitleRarity] smallint NOT NULL,
    CONSTRAINT [PK_TitleDef] PRIMARY KEY CLUSTERED ([TitleID])
);
GO
CREATE TABLE dbo.[UserInfo] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [Password] varchar(64) NOT NULL,
    [RegisDay] varchar(50) NOT NULL,
    [Flag] int NOT NULL CONSTRAINT [DF_UserInfo_Flag] DEFAULT ((98)),
    [Active] int NOT NULL,
    [ActiveCode] varchar(50) NOT NULL,
    [Coins] int NOT NULL,
    [Email] varchar(150) NOT NULL,
    [GameMasterType] int NOT NULL,
    [GameMasterLevel] int NOT NULL,
    [GameMasterMacAddress] varchar(20) NOT NULL,
    [CoinsTraded] int NOT NULL,
    [BanStatus] int NOT NULL CONSTRAINT [DF_UserInfo_BanStatus] DEFAULT ((0)),
    [UnbanDate] datetime NULL,
    [IsMuted] int NOT NULL CONSTRAINT [DF_UserInfo_IsMuted] DEFAULT ((0)),
    [MuteCount] int NOT NULL CONSTRAINT [DF_UserInfo_MuteCount] DEFAULT ((0)),
    [UnmuteDate] datetime NULL,
    CONSTRAINT [PK_UserInfo] PRIMARY KEY CLUSTERED ([ID])
);
GO

CREATE PROCEDURE [dbo].[GiveWantedMoriphTitlesBasedOnKills]
AS
BEGIN

	SET NOCOUNT ON;

    DELETE FROM [UserDB].[dbo].[CharacterTitleList] WHERE TitleID IN (50, 51, 52, 53, 54)

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 50, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1258 AND CMKT.KillCount > 50

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 51, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1258 AND CMKT.KillCount > 250

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 52, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1258 AND CMKT.KillCount > 500

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 53, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1258 AND CMKT.KillCount > 1250

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 54, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1258 AND CMKT.KillCount > 2500

END

GO

CREATE PROCEDURE [dbo].[GiveWantedWolfTitlesBasedOnKills]
AS
BEGIN

	SET NOCOUNT ON;

    DELETE FROM [UserDB].[dbo].[CharacterTitleList] WHERE TitleID IN (70, 71, 72, 73, 74)

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 70, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1253 AND CMKT.KillCount > 50

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 71, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1253 AND CMKT.KillCount > 250

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 72, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1253 AND CMKT.KillCount > 500

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 73, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1253 AND CMKT.KillCount > 1250

	INSERT INTO [UserDB].[dbo].[CharacterTitleList] ([CharacterID],[TitleID],[DateAcquired])
	SELECT CMKT.CharacterID, 74, GetDate()
	FROM [UserDB].[dbo].[CharacterMonsterKillTracker] AS CMKT
	WHERE CMKT.MonsterID = 1253 AND CMKT.KillCount > 2500

END

GO

CREATE   PROCEDURE dbo.PTLocalArchive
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

CREATE   PROCEDURE dbo.PTLocalRank3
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
INSERT INTO dbo.[CharacterExpDef] ([Level],[ExpRequired]) VALUES
(1,0),
(2,1000),
(3,2500),
(4,5000),
(5,9500),
(6,17100),
(7,29925),
(8,51471),
(9,87500),
(10,140001),
(11,212801),
(12,306434),
(13,416750),
(14,537608),
(15,672010),
(16,833293),
(17,1024950),
(18,1250439),
(19,1515533),
(20,1824702),
(21,2182343),
(22,2592624),
(23,3059296),
(24,3591614),
(25,4195005),
(26,4874596),
(27,5635033),
(28,6480288),
(29,7413449),
(30,8443919),
(31,9575404),
(32,10820207),
(33,12194373),
(34,13706475),
(35,15378665),
(36,17224105),
(37,19273774),
(38,21548079),
(39,24069204),
(40,26861232),
(41,29950274),
(42,33364605),
(43,37134805),
(44,41293904),
(45,45836233),
(46,50878219),
(47,56474823),
(48,62687054),
(49,69582630),
(50,77236719),
(51,85809995),
(52,95334904),
(53,105917079),
(54,117673875),
(55,130735675),
(56,145312702),
(57,161515069),
(58,179523999),
(59,199540925),
(60,221789738),
(61,246630189),
(62,274252770),
(63,304969080),
(64,339125617),
(65,377107687),
(66,419532302),
(67,466729685),
(68,519236775),
(69,577650912),
(70,642636640),
(71,715254581),
(72,796078348),
(73,886035202),
(74,986157179),
(75,1097592941),
(76,1222169740),
(77,1360886005),
(78,1515346567),
(79,1687338402),
(80,1878851311),
(81,2104313468),
(82,2356831084),
(83,2639650815),
(84,2956408912),
(85,3311177982),
(86,3708519340),
(87,4153541661),
(88,4651966660),
(89,5210202659),
(90,6252243191),
(91,7502691829),
(92,9003230195),
(93,10803876234),
(94,12964651481),
(95,15557581778),
(96,18669098134),
(97,22402917760),
(98,26883501313),
(99,32260201575),
(100,38712241890);
GO
INSERT INTO dbo.[CharacterExpDef] ([Level],[ExpRequired]) VALUES
(101,46454690268),
(102,55745628322),
(103,66894753987),
(104,80273704784),
(105,96328445741),
(106,115594134890),
(107,138712961868),
(108,166455554241),
(109,199746665090),
(110,239695000000),
(111,287635000000),
(112,345162000000),
(113,414194000000),
(114,497033000000),
(115,596457000000),
(116,715728000000),
(117,858874000000),
(118,1030644000000),
(119,1236778000000),
(120,1484134000000),
(121,1706754000000),
(122,1962767000000),
(123,2257182000000),
(124,2595760000000),
(125,2985124000000),
(126,3432893000000),
(127,3947827000000),
(128,4540001000000),
(129,5221001000000),
(130,5899731000000),
(131,6666696000000),
(132,7533367000000),
(133,8512701000000),
(134,9619356000000),
(135,10869872000000),
(136,12282956000000),
(137,13879740000000),
(138,15684107000000),
(139,17723040000000),
(140,19672575000000),
(141,21836558000000),
(142,24238580000000),
(143,26904824000000),
(144,29864354000000),
(145,33149433000000),
(146,36795871000000),
(147,40843417000000),
(148,45336193000000),
(149,50323174000000),
(150,55858723000000);
GO
INSERT INTO dbo.[TitleDef] ([TitleID],[TitleCategory],[SubCategory],[Title],[TitleRarity]) VALUES
(1,N'Seasonal',NULL,N'S1 Participant',2),
(2,N'Seasonal',NULL,N'S1 Contender',3),
(3,N'Seasonal',NULL,N'S1 Legend',4),
(4,N'Seasonal',NULL,N'S1 Queen Archer',5),
(5,N'Seasonal',NULL,N'S1 King Fighter',5),
(6,N'Seasonal',NULL,N'S1 King Mech',5),
(7,N'Seasonal',NULL,N'S1 King Pikeman',5),
(8,N'Seasonal',NULL,N'S1 King Magician',5),
(9,N'Seasonal',NULL,N'S1 Queen Priestess',5),
(10,N'Seasonal',NULL,N'S1 Queen Atalanta',5),
(11,N'Seasonal',NULL,N'S1 King Knight',5),
(12,N'Seasonal',NULL,N'S1 King Shaman',5),
(13,N'Seasonal',NULL,N'S1 Queen Assassin',5),
(14,N'Seasonal',NULL,N'S1 Top Player',6),
(50,N'WantedMoriph',NULL,N'Moriph Hunter',1),
(51,N'WantedMoriph',NULL,N'Moriph Enforcer',2),
(52,N'WantedMoriph',NULL,N'Moriph Slayer',3),
(53,N'WantedMoriph',NULL,N'Moriph Destroyer',4),
(54,N'WantedMoriph',NULL,N'Moriph Executioner',5),
(55,N'WantedMoriph',NULL,N'Champion Of Moriph',4),
(56,N'WantedMoriph',NULL,N'Master Of Moriph',5),
(100,N'Custom',NULL,N'The Ban Hammer',6),
(101,N'Custom',NULL,N'Destroyer of Metas',5),
(102,N'Custom',NULL,N'Now You See Me',5);
GO

CREATE TABLE dbo.Tier4ArenaEntry(
 CharacterID int NOT NULL PRIMARY KEY, QuestID int NOT NULL, AmuletRecord int NOT NULL, AmuletHandIn datetime NOT NULL,
 Won bit NOT NULL DEFAULT 0);
GO
CREATE PROCEDURE dbo.Tier4TrialAction
    @character int, @quest int, @action varchar(12)
AS
BEGIN
    SET NOCOUNT ON;
    SET XACT_ABORT ON;
    IF @quest NOT IN (5060,5070) OR @character<=0 THROW 51010,'Invalid trial',1;
    DECLARE @result int=0,@record int,@handin datetime,@spent int,@spentDate datetime,@won bit;
    BEGIN TRAN;
    SELECT @spent=AmuletRecord,@spentDate=AmuletHandIn,@won=Won
    FROM dbo.Tier4ArenaEntry WITH(UPDLOCK,HOLDLOCK) WHERE CharacterID=@character AND QuestID=@quest;
    IF @action='paid'
    BEGIN
        IF EXISTS(SELECT 1 FROM dbo.CharacterQuest WHERE CharacterID=@character AND QuestID=@quest+3 AND EndDate IS NOT NULL)
            SET @result=1;
    END
    ELSE IF EXISTS (SELECT 1 FROM dbo.CharacterQuest WHERE CharacterID=@character AND QuestID=@quest AND EndDate IS NULL)
    BEGIN
        SELECT TOP(1) @record=ID,@handin=EndDate FROM dbo.CharacterQuest
        WHERE CharacterID=@character AND QuestID=@quest+3 AND EndDate IS NOT NULL ORDER BY EndDate DESC,ID DESC;
        IF @action='enter' AND ISNULL(@won,0)=0 AND @record IS NOT NULL AND
           (@spent IS NULL OR @record<>@spent OR @handin<>@spentDate)
        BEGIN
            IF @spent IS NULL INSERT dbo.Tier4ArenaEntry VALUES(@character,@quest,@record,@handin,0);
            ELSE UPDATE dbo.Tier4ArenaEntry SET AmuletRecord=@record,AmuletHandIn=@handin WHERE CharacterID=@character;
            SET @result=1;
        END
        ELSE IF @action='refund' AND @won=0
            DELETE dbo.Tier4ArenaEntry WHERE CharacterID=@character AND QuestID=@quest;
        ELSE IF @action='win' AND @spent IS NOT NULL
        BEGIN
            UPDATE dbo.Tier4ArenaEntry SET Won=1 WHERE CharacterID=@character AND QuestID=@quest;
            SET @result=2;
        END
        ELSE IF @won=1 SET @result=2;
        -- Concession bypasses the client's ordinary kill counter. Refresh the
        -- persisted count at hand-in too, in case a stale update arrived.
        IF @result=2 AND @action IN ('win','status')
            UPDATE dbo.CharacterQuest SET MonsterCount='1'
            WHERE CharacterID=@character AND QuestID=@quest AND EndDate IS NULL;
    END
    COMMIT;
    SELECT @result;
END
GO

CREATE TABLE dbo.AutoPlayAccount (
    AccountID int NOT NULL PRIMARY KEY,
    UsageDay date NULL,
    UsedMs int NOT NULL DEFAULT 0 CHECK (UsedMs BETWEEN 0 AND 3600000),
    ActiveCharacter int NULL,
    LastActiveUTC datetime2(3) NULL
);
GO
-- CharacterID is taken from the authenticated server session, never the packet.
-- Mode 0 reads status, 1 starts/renews, 2 stops (also used during manual walking).
-- Pass is 1 while the character has an Auto Play item running.
CREATE PROCEDURE dbo.AutoPlayTime @CharacterID int, @Mode int, @Pass bit = 0
AS
BEGIN
    SET NOCOUNT ON;
    SET XACT_ABORT ON;
    IF @Mode NOT IN (0,1,2) OR @Mode IS NULL RETURN;
    DECLARE @account int, @admin bit, @day date, @used int,
            @owner int, @last datetime2(3), @elapsed int=0;
    SELECT @account=u.ID, @admin=IIF(u.GameMasterType=1 AND u.GameMasterLevel=4,1,0)
    FROM dbo.CharacterInfo c JOIN dbo.UserInfo u ON u.AccountName=c.AccountName
    WHERE c.ID=@CharacterID AND u.Active=1;
    IF @account IS NULL RETURN;

    BEGIN TRANSACTION;
    SELECT @day=UsageDay,@used=UsedMs,@owner=ActiveCharacter,@last=LastActiveUTC
    FROM dbo.AutoPlayAccount WITH (UPDLOCK,HOLDLOCK) WHERE AccountID=@account;
    IF @@ROWCOUNT=0 INSERT dbo.AutoPlayAccount(AccountID) VALUES (@account);

    DECLARE @now datetime2(3)=SYSDATETIME(), @utc datetime2(3)=SYSUTCDATETIME();
    DECLARE @today date=CAST(@now AS date), @unlimited bit=IIF(@admin=1 OR @Pass=1,1,0);
    IF @day IS NULL OR @day<>@today SET @used=0;

    -- The client stops after ten seconds without a renewal. An abandoned
    -- connection cannot keep accruing charges until the next login.
    IF @last IS NOT NULL
    BEGIN
        DECLARE @gap bigint=DATEDIFF_BIG(millisecond,@last,@utc);
        SET @elapsed=CASE WHEN @gap<0 THEN 0 WHEN @gap>10000 THEN 10000 ELSE @gap END;
        IF @day<>@today
        BEGIN
            DECLARE @sinceMidnight int=DATEDIFF(millisecond,CAST(@today AS datetime2),@now);
            SET @elapsed=CASE WHEN @gap-@sinceMidnight>=10000 THEN 0
                         WHEN @gap>10000 THEN 10000-(@gap-@sinceMidnight)
                         WHEN @elapsed>@sinceMidnight THEN @sinceMidnight ELSE @elapsed END;
        END;
        SET @used=IIF(@used+@elapsed>3600000,3600000,@used+@elapsed);
        -- The item belongs to one character, so it only ends that character's lease.
        IF @gap>=10000 OR @used=3600000 OR (@unlimited=1 AND @owner=@CharacterID) SET @owner=NULL;
    END;

    DECLARE @busy bit=IIF(@owner IS NOT NULL AND @owner<>@CharacterID,1,0);
    IF @busy=0 AND @Mode<>0
        SET @owner=IIF(@Mode=1 AND @unlimited=0 AND @used<3600000,@CharacterID,NULL);

    -- A status read or competing session must never extend another lease.
    IF @owner IS NULL OR (@busy=0 AND @Mode=1)
    UPDATE dbo.AutoPlayAccount SET UsageDay=@today,UsedMs=@used,
        ActiveCharacter=@owner,LastActiveUTC=IIF(@owner IS NULL,NULL,@utc)
    WHERE AccountID=@account;
    COMMIT;
    SELECT CASE WHEN @unlimited=1 THEN -1 WHEN @busy=1 THEN -3 ELSE 3600000-@used END AS RemainingMs,
        DATEDIFF(millisecond,@now,DATEADD(day,1,CAST(@today AS datetime2))) AS ResetMs;
END;
GO
-- The Market. MarketStall is the shop of a character, open while ClosesAt is ahead.
-- Look is what the owner wore, for the figure that stands at the shop.
-- MarketItem keeps every item that was ever in a shop, with the complete item, so a loss can be repaired.
-- State: 0 in the shop, 1 sold, 2 taken back, 3 sold and cleared from the sales history. Currency: 0 gold, 1 credits (UserInfo.Coins).
-- Paid is 1 once the seller has the money. Credits arrive with the sale, gold when the seller is in the game.
CREATE TABLE dbo.[MarketStall] (
    [CharacterID] int NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [CharacterName] varchar(32) NOT NULL,
    [Title] varchar(40) NOT NULL,
    [OnMarket] bit NOT NULL CONSTRAINT [DF_MarketStall_OnMarket] DEFAULT ((1)),
    [Map] int NOT NULL CONSTRAINT [DF_MarketStall_Map] DEFAULT ((0)),
    [X] int NOT NULL CONSTRAINT [DF_MarketStall_X] DEFAULT ((0)),
    [Y] int NOT NULL CONSTRAINT [DF_MarketStall_Y] DEFAULT ((0)),
    [Z] int NOT NULL CONSTRAINT [DF_MarketStall_Z] DEFAULT ((0)),
    [OpenedAt] datetime NULL,
    [ClosesAt] datetime NULL,
    [Look] varbinary(64) NULL,
    CONSTRAINT [PK_MarketStall] PRIMARY KEY CLUSTERED ([CharacterID])
);
GO
CREATE TABLE dbo.[MarketItem] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [CharacterID] int NOT NULL,
    [Slot] int NOT NULL,
    [State] int NOT NULL CONSTRAINT [DF_MarketItem_State] DEFAULT ((0)),
    [ItemCode] int NOT NULL,
    [ItemName] varchar(32) NOT NULL,
    [Chk1] int NOT NULL,
    [Chk2] int NOT NULL,
    [Item] varbinary(1024) NOT NULL,
    [Price] int NOT NULL CONSTRAINT [DF_MarketItem_Price] DEFAULT ((0)) CHECK ([Price] >= 0),
    [Currency] int NOT NULL CONSTRAINT [DF_MarketItem_Currency] DEFAULT ((0)) CHECK ([Currency] IN (0,1)),
    [DisplayOnly] int NOT NULL CONSTRAINT [DF_MarketItem_DisplayOnly] DEFAULT ((0)),
    [ListedAt] datetime NOT NULL CONSTRAINT [DF_MarketItem_ListedAt] DEFAULT (getdate()),
    [EndedAt] datetime NULL,
    [BuyerID] int NULL,
    [BuyerName] varchar(32) NULL,
    [Fee] int NOT NULL CONSTRAINT [DF_MarketItem_Fee] DEFAULT ((0)),
    [Paid] int NOT NULL CONSTRAINT [DF_MarketItem_Paid] DEFAULT ((0)),
    CONSTRAINT [PK_MarketItem] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE INDEX [IX_MarketItem_Character] ON dbo.[MarketItem] ([CharacterID], [State], [EndedAt]);
GO
-- Sells one item. The login server has already taken the gold of the buyer. Credits change hands here,
-- together with the item or not at all.
-- Result: 0 sold, 1 no longer for sale at this price, 2 not enough credits, 3 the seller's account is missing.
CREATE PROCEDURE dbo.MarketBuy @ID int, @Buyer int, @BuyerAccount varchar(32), @BuyerName varchar(32),
    @Price int, @Currency int, @Fee int
AS
BEGIN
    SET NOCOUNT ON;
    SET XACT_ABORT ON;
    DECLARE @seller varchar(32);
    BEGIN TRANSACTION;
    UPDATE i SET State=1, EndedAt=GETDATE(), BuyerID=@Buyer, BuyerName=@BuyerName, Fee=@Fee,
        Paid=IIF(@Currency=1,1,0), @seller=s.AccountName
    FROM dbo.MarketItem i JOIN dbo.MarketStall s ON s.CharacterID=i.CharacterID
    WHERE i.ID=@ID AND i.State=0 AND i.DisplayOnly=0 AND i.Price=@Price AND i.Currency=@Currency
        AND @Price>0 AND @Fee>=0 AND @Fee<=@Price AND i.CharacterID<>@Buyer AND s.ClosesAt>GETDATE();
    IF @@ROWCOUNT<>1 BEGIN ROLLBACK; SELECT 1 AS Result; RETURN; END;
    IF @Currency=1
    BEGIN
        UPDATE dbo.UserInfo SET Coins=Coins-@Price WHERE AccountName=@BuyerAccount AND Coins>=@Price;
        IF @@ROWCOUNT<>1 BEGIN ROLLBACK; SELECT 2 AS Result; RETURN; END;
        UPDATE dbo.UserInfo SET Coins=Coins+@Price-@Fee WHERE AccountName=@seller;
        IF @@ROWCOUNT<>1 BEGIN ROLLBACK; SELECT 3 AS Result; RETURN; END;
    END;
    COMMIT;
    SELECT 0 AS Result;
END;
GO
