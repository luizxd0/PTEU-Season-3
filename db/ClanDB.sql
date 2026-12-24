CREATE TABLE dbo.[BBSMain] (
    [IDX] int NOT NULL,
    [MIDX] int NOT NULL,
    [Userid] varchar(25) NOT NULL,
    [WriteName] varchar(100) NOT NULL,
    [Title] varchar(600) NOT NULL,
    [Content] text NOT NULL,
    [SelServer] int NOT NULL,
    [RegiDate] datetime NOT NULL,
    [RegiIP] char(15) NOT NULL,
    [Hit] int NOT NULL,
    [CountCom] int NOT NULL,
    [NickName] varchar(32) NULL
);
GO
CREATE TABLE dbo.[BBSSub] (
    [SIDX] int NOT NULL,
    [MINDEX] int NOT NULL,
    [Userid] varchar(25) NOT NULL,
    [WriteName] varchar(100) NOT NULL,
    [Content] text NOT NULL,
    [RegiDate] datetime NOT NULL,
    [RegiIP] char(15) NOT NULL,
    [NickName] varchar(32) NULL
);
GO
CREATE TABLE dbo.[BellatraPersonalScore] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [CharacterName] varchar(32) NOT NULL,
    [Kills] int NOT NULL,
    [Score] int NOT NULL,
    [Date] varchar(50) NOT NULL,
    CONSTRAINT [PK_BellatraPersonalScore] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[BellatraPersonalScoreNew] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [CharacterID] int NOT NULL,
    [CharacterName] varchar(32) NOT NULL,
    [CharacterClass] int NOT NULL,
    [CharacterLevel] int NOT NULL,
    [Kills] int NOT NULL,
    [Score] int NOT NULL,
    [UnixTime] int NOT NULL,
    [Date] datetime NOT NULL,
    CONSTRAINT [PK_BellatraPersonalScoreNew] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[BellatraTeamScore] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [CharacterName] varchar(32) NOT NULL,
    [JobCode] int NOT NULL,
    [Level] int NOT NULL,
    [ClanCode] int NOT NULL,
    [Score] int NOT NULL,
    [Kills] int NOT NULL,
    [TotalPoint] int NOT NULL,
    [TotalUser] int NOT NULL,
    [SuccessUser] int NOT NULL,
    [Code] int NOT NULL,
    [Quake] int NOT NULL,
    [StunSeal] int NOT NULL,
    [FreezeSeal] int NOT NULL,
    [RabieSeal] int NOT NULL,
    [StygianSeal] int NOT NULL,
    [GuardianSaintSeal] int NOT NULL,
    [PointBag] int NOT NULL,
    [Date] varchar(50) NOT NULL,
    CONSTRAINT [PK_BellatraTeamScore] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[ChipLog] (
    [LgIDX] int NOT NULL,
    [CIDX] int NOT NULL,
    [CServer] int NOT NULL,
    [Userid] varchar(50) NOT NULL,
    [Chname] varchar(50) NOT NULL,
    [Permi] char(2) NOT NULL,
    [RegiDate] datetime NOT NULL
);
GO
CREATE TABLE dbo.[CL] (
    [IDX] int IDENTITY(1,1) NOT NULL,
    [ClanName] nvarchar(50) NOT NULL,
    [Note] text NOT NULL,
    [NoteCnt] int NOT NULL,
    [UserID] nvarchar(50) NULL,
    [ClanZang] nvarchar(50) NOT NULL,
    [Flag] int NOT NULL,
    [MemCnt] int NOT NULL,
    [MIconCnt] int NOT NULL,
    [RegiDate] datetime NOT NULL,
    [LimitDate] datetime NOT NULL,
    [SodDate] datetime NULL,
    [DelActive] char(1) NOT NULL,
    [PFlag] int NOT NULL,
    [KFlag] int NOT NULL,
    [Cpoint] int NULL,
    [CWin] int NULL,
    [CFail] int NULL,
    [ClanMoney] bigint NULL,
    [CNFlag] int NULL,
    [SiegeMoney] bigint NULL
);
GO
CREATE TABLE dbo.[ClanHome] (
    [IDX] int NOT NULL,
    [MIDX] int NOT NULL,
    [SelServer] int NOT NULL,
    [Intro] nvarchar(300) NULL,
    [Image] nvarchar(50) NULL,
    [Skin] int NULL,
    [PrivHome] int NULL,
    [PrivMem] int NULL,
    [PrivBoard] int NULL
);
GO
CREATE TABLE dbo.[ClanList] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [ClanName] varchar(32) NOT NULL,
    [ClanLeader] varchar(32) NOT NULL,
    [Note] varchar(50) NOT NULL,
    [AccountName] varchar(20) NOT NULL,
    [MembersCount] int NOT NULL,
    [IconID] int NOT NULL,
    [RegisDate] int NOT NULL,
    [LimitDate] int NOT NULL,
    [DeleteActive] int NOT NULL,
    [Flag] int NOT NULL,
    [SiegeWarPoints] int NOT NULL,
    [BellatraPoints] int NOT NULL,
    [SiegeWarGold] int NOT NULL,
    [BellatraGold] int NOT NULL,
    [BellatraDate] bigint NOT NULL,
    [LoginMessage] varchar(128) NOT NULL,
    [Emblem] varbinary(4096) NULL,
    CONSTRAINT [CK_ClanEmblem] CHECK (DATALENGTH([Emblem]) = 4096),
    CONSTRAINT [PK_ClanList] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[ClanMainCharChangeLog] (
    [IDX] int NOT NULL,
    [UserID] varchar(50) NULL,
    [BeforeCharName] varchar(50) NULL,
    [AfterCharName] varchar(50) NULL,
    [CServer] int NULL,
    [RegiDate] datetime NULL
);
GO
CREATE TABLE dbo.[ClanMainDeleted] (
    [IDX] int NOT NULL,
    [MIDX] int NOT NULL,
    [ClanName] nvarchar(50) NOT NULL,
    [Userid] nvarchar(50) NULL,
    [ClanZang] nvarchar(50) NOT NULL,
    [Flag] int NOT NULL,
    [MemCnt] int NOT NULL,
    [MIConCnt] int NOT NULL,
    [RegiDate] datetime NOT NULL,
    [LimitDate] datetime NOT NULL,
    [DelDate] datetime NOT NULL,
    [DelActive] char(1) NOT NULL,
    [PFlag] int NOT NULL,
    [KFlag] int NOT NULL,
    [DelState] char(1) NOT NULL,
    [DelCase] char(10) NOT NULL,
    [Server] int NOT NULL
);
GO
CREATE TABLE dbo.[ClanMainView] (
    [IDX] int NOT NULL,
    [ClanName] nvarchar(50) NOT NULL,
    [Note] text NOT NULL,
    [NoteCnt] int NOT NULL,
    [UserID] nvarchar(50) NULL,
    [ClanZang] nvarchar(50) NOT NULL,
    [Flag] int NOT NULL,
    [MemCnt] int NOT NULL,
    [MIconCnt] int NOT NULL,
    [RegiDate] datetime NOT NULL,
    [LimitDate] datetime NOT NULL,
    [DelActive] char(1) NOT NULL,
    [PFlag] int NOT NULL,
    [KFlag] int NOT NULL,
    [Cpoint] int NULL,
    [CWin] int NULL,
    [CFail] int NULL,
    [ClanMoney] bigint NULL,
    [CNFlag] int NULL,
    [SiegeMoney] bigint NULL,
    [Server] varchar(1) NOT NULL
);
GO
CREATE TABLE dbo.[ClanMoneyLog] (
    [IDX] int NOT NULL,
    [CIDX] int NULL,
    [UserID] varchar(50) NULL,
    [chName] varchar(50) NULL,
    [ServerName] varchar(50) NULL,
    [Operator] varchar(50) NULL,
    [OperCode] char(10) NULL,
    [ClanMoney] bigint NULL,
    [RegistDay] datetime NULL,
    [Note] varchar(50) NULL
);
GO
CREATE TABLE dbo.[ClanSubCharChangeLog] (
    [IDX] int NOT NULL,
    [UserID] varchar(50) NULL,
    [BeforeCharName] varchar(50) NULL,
    [AfterCharName] varchar(50) NULL,
    [CServer] int NULL,
    [RegiDate] datetime NULL
);
GO
CREATE TABLE dbo.[ClanSubDeleted] (
    [IDX] int NOT NULL,
    [MIDX] int NOT NULL,
    [userid] nvarchar(50) NOT NULL,
    [ChName] nvarchar(50) NOT NULL,
    [ChType] int NULL,
    [ChLv] int NULL,
    [ClanName] nvarchar(50) NULL,
    [Permi] char(2) NOT NULL,
    [JoinDate] datetime NOT NULL,
    [DelActive] char(1) NOT NULL,
    [PFlag] int NOT NULL,
    [KFlag] int NOT NULL,
    [DelDate] datetime NOT NULL,
    [DelState] char(1) NOT NULL,
    [DelCase] char(10) NULL,
    [Server] int NOT NULL
);
GO
CREATE TABLE dbo.[ClanSubView] (
    [IDX] int NOT NULL,
    [MIDX] int NOT NULL,
    [userid] nvarchar(50) NOT NULL,
    [ChName] nvarchar(50) NOT NULL,
    [ChType] int NULL,
    [ChLv] int NULL,
    [ClanName] nvarchar(50) NULL,
    [Permi] char(2) NOT NULL,
    [JoinDate] datetime NOT NULL,
    [DelActive] char(1) NOT NULL,
    [PFlag] int NOT NULL,
    [KFlag] int NOT NULL,
    [Server] varchar(1) NOT NULL
);
GO
CREATE TABLE dbo.[ClanTicket] (
    [SNo] int NULL,
    [ServerName] varchar(50) NULL,
    [MIDX] int NULL,
    [ClanName] varchar(50) NULL,
    [ClanJang] int NULL,
    [ClanImage] varchar(50) NULL,
    [UserID] varchar(25) NULL,
    [ChName] varchar(50) NULL,
    [GPCode] varchar(20) NULL,
    [LogonTime] datetime NULL,
    [IP] varchar(20) NULL,
    [RNo] int NULL,
    [Flag] int NULL
);
GO
CREATE TABLE dbo.[CT] (
    [SNo] int NULL,
    [ServerName] varchar(50) NULL,
    [MIDX] int NULL,
    [ClanName] varchar(50) NULL,
    [ClanJang] int NULL,
    [ClanImage] varchar(50) NULL,
    [UserID] varchar(25) NULL,
    [ChName] varchar(50) NULL,
    [GPCode] varchar(20) NULL,
    [LogonTime] datetime NULL,
    [IP] varchar(20) NULL,
    [RNo] int NULL,
    [Flag] int NULL
);
GO
CREATE TABLE dbo.[GameNotice] (
    [UserID] varchar(50) NULL,
    [ChName] varchar(50) NULL,
    [Server] int NULL,
    [PFlag] int NULL,
    [Txt] varchar(1000) NULL,
    [Flag] tinyint NULL
);
GO
CREATE TABLE dbo.[GameNoticeGroup] (
    [IDX] int NOT NULL,
    [GroupCD] int NOT NULL,
    [MainCD] int NOT NULL,
    [DetailCD] int NOT NULL,
    [Title] varchar(50) NOT NULL,
    [Content] text NOT NULL,
    [FromDay] datetime NOT NULL,
    [ToDay] datetime NOT NULL,
    [RegistDay] datetime NOT NULL,
    [DelActive] int NOT NULL,
    [Hit] int NOT NULL,
    [Flag] tinyint NULL
);
GO
CREATE TABLE dbo.[GameNoticePrivate] (
    [IDX] int NOT NULL,
    [Userid] varchar(50) NOT NULL,
    [Title] varchar(50) NOT NULL,
    [Content] text NOT NULL,
    [FromDay] datetime NOT NULL,
    [ToDay] datetime NOT NULL,
    [RegistDay] datetime NOT NULL,
    [DelActive] int NOT NULL,
    [Hit] int NOT NULL,
    [Flag] tinyint NULL
);
GO
CREATE TABLE dbo.[LI] (
    [IMG] int NOT NULL,
    [ID] int NOT NULL
);
GO
CREATE TABLE dbo.[Notice] (
    [IDX] int NOT NULL,
    [MIDX] int NOT NULL,
    [Userid] varchar(25) NOT NULL,
    [WriteName] varchar(100) NOT NULL,
    [Title] varchar(600) NOT NULL,
    [Content] text NOT NULL,
    [SelServer] int NOT NULL,
    [RegiDate] datetime NOT NULL,
    [RegiIP] char(15) NOT NULL,
    [Hit] int NOT NULL
);
GO
CREATE TABLE dbo.[PRBbsFile] (
    [IDX] int NOT NULL,
    [MINDEX] int NOT NULL,
    [FileName] varchar(255) NOT NULL,
    [FileSize] varchar(100) NOT NULL,
    [RegiDate] datetime NOT NULL
);
GO
CREATE TABLE dbo.[PRBBSMain] (
    [IDX] int NOT NULL,
    [PMNo] varchar(20) NOT NULL,
    [Userid] varchar(25) NOT NULL,
    [Title] varchar(600) NOT NULL,
    [Content] text NOT NULL,
    [UserName] varchar(100) NOT NULL,
    [ClanIdx] int NOT NULL,
    [SelServer] int NOT NULL,
    [RegiDate] datetime NOT NULL,
    [RegiIP] char(15) NOT NULL,
    [Hit] int NOT NULL,
    [CountCom] int NOT NULL
);
GO
CREATE TABLE dbo.[PRBBSSub] (
    [SIDX] int NOT NULL,
    [MINDEX] int NOT NULL,
    [PMNo] varchar(20) NOT NULL,
    [userid] varchar(25) NOT NULL,
    [writename] varchar(100) NOT NULL,
    [Content] text NOT NULL,
    [RegiDate] datetime NOT NULL,
    [RegiIP] char(15) NOT NULL,
    [UserName] varchar(100) NOT NULL
);
GO
CREATE TABLE dbo.[SiegeClanList] (
    [IDX] int NOT NULL,
    [UserID] varchar(50) NOT NULL,
    [CharName] varchar(50) NOT NULL,
    [ClanName] varchar(50) NOT NULL,
    [TaxRate] int NOT NULL,
    [ServerName] varchar(50) NOT NULL,
    [Server] tinyint NOT NULL,
    [OperFrom] datetime NULL,
    [OperTo] datetime NULL,
    [RegistDay] datetime NOT NULL
);
GO
CREATE TABLE dbo.[SiegeCurrentList] (
    [IDX] int NOT NULL,
    [CIDX] int NULL,
    [UserID] varchar(50) NULL,
    [chName] varchar(50) NULL,
    [ServerName] varchar(50) NULL,
    [Operator] varchar(50) NULL,
    [OperCode] char(10) NULL,
    [SiegeMoney] bigint NULL,
    [RegistDay] datetime NULL
);
GO
CREATE TABLE dbo.[SiegeMoneyLog] (
    [IDX] int IDENTITY(1,1) NOT NULL,
    [CIDX] int NULL,
    [UserID] varchar(50) NULL,
    [chName] varchar(50) NULL,
    [ServerName] varchar(50) NULL,
    [Operator] varchar(50) NULL,
    [OperCode] char(10) NULL,
    [SiegeMoney] bigint NULL,
    [RegistDay] datetime NULL
);
GO
CREATE TABLE dbo.[SiegeMoneyTax] (
    [DNo] int IDENTITY(1,1) NOT NULL,
    [IDX] int NULL,
    [Mixing] bigint NULL,
    [Aging] bigint NULL,
    [Shop] bigint NULL,
    [Poison1] bigint NULL,
    [Poison2] bigint NULL,
    [Poison3] bigint NULL,
    [Force] bigint NULL,
    [Warpgate] bigint NULL,
    [Skill] bigint NULL,
    [Total] bigint NULL,
    [Tax] bigint NULL,
    [ServerName] varchar(50) NULL,
    [RegistDay] datetime NULL
);
GO
CREATE TABLE dbo.[UL] (
    [IDX] int NOT NULL,
    [MIDX] int IDENTITY(1,1) NOT NULL,
    [userid] nvarchar(50) NOT NULL,
    [ChName] nvarchar(50) NOT NULL,
    [ChType] int NULL,
    [ChLv] int NULL,
    [ClanName] nvarchar(50) NULL,
    [Permi] char(2) NOT NULL,
    [JoinDate] datetime NOT NULL,
    [DelActive] char(1) NOT NULL,
    [PFlag] int NOT NULL,
    [KFlag] int NOT NULL,
    [MIconCnt] int NOT NULL
);
GO

-- Action numbers match shared/NativeClans.h. Only the game server calls
-- Join, after validating the invitation and both connected sessions.
CREATE PROCEDURE dbo.ChangeClan
    @actor int, @action int, @expected int, @target int,
    @name varchar(32), @pixels varbinary(max) = NULL
AS
BEGIN
    SET NOCOUNT ON;
    SET XACT_ABORT ON;
    DECLARE @id int, @leader varchar(32), @character varchar(32), @account varchar(32),
            @peer varchar(32), @otherAccount varchar(32), @otherClan int,
            @clan varchar(32), @icon int, @count int, @lock int,
            @error varchar(96) = '', @now int = DATEDIFF(second,'19700101',GETUTCDATE());

    BEGIN TRANSACTION;
    -- Serialize infrequent edits across game processes, including name allocation.
    EXEC @lock = sys.sp_getapplock @Resource='NativeClans', @LockMode='Exclusive',
        @LockOwner='Transaction', @LockTimeout=2000;
    IF @lock < 0 THROW 51000, 'Clan update busy', 1;

    SELECT @id=ClanID, @character=Name, @account=AccountName
      FROM UserDB.dbo.CharacterInfo WITH (UPDLOCK,HOLDLOCK) WHERE ID=@actor;
    IF @target > 0
        SELECT @otherClan=ClanID, @peer=Name, @otherAccount=AccountName
          FROM UserDB.dbo.CharacterInfo WITH (UPDLOCK,HOLDLOCK) WHERE ID=@target;
    SELECT @clan=ClanName, @leader=ClanLeader, @icon=IconID
      FROM dbo.ClanList WITH (UPDLOCK,HOLDLOCK) WHERE ID=@expected;
    SELECT @count=COUNT(*) FROM UserDB.dbo.CharacterInfo WHERE ClanID=@expected;

    IF @id IS NULL OR @action NOT BETWEEN 1 AND 7
        SET @error='Character or action unavailable.';
    ELSE IF @action=1 -- Create
    BEGIN
        IF @id<>0 OR @expected<>0 SET @error='You already belong to a clan.';
        ELSE IF DATALENGTH(@name) NOT BETWEEN 3 AND 16 OR LEN(@name)<>DATALENGTH(@name)
             OR @name COLLATE Latin1_General_100_BIN2 LIKE '%[^a-zA-Z0-9]%'
            SET @error='Use 3 to 16 letters and numbers.';
        ELSE IF LEN(@account)>20 SET @error='Clan leader accounts must fit 20 characters.';
        ELSE IF EXISTS(SELECT 1 FROM dbo.ClanList WHERE ClanName=@name)
             OR EXISTS(SELECT 1 FROM dbo.CL WHERE ClanName=@name)
            SET @error='That clan name is taken.';
        ELSE
        BEGIN
            INSERT dbo.ClanList (ClanName,ClanLeader,Note,AccountName,MembersCount,IconID,
                RegisDate,LimitDate,DeleteActive,Flag,SiegeWarPoints,BellatraPoints,
                SiegeWarGold,BellatraGold,BellatraDate,LoginMessage)
            VALUES (@name,@character,'',@account,1,0,@now,0,0,0,0,0,0,0,0,'');
            SET @id=CONVERT(int,SCOPE_IDENTITY());
            -- Preserve the ten-digit icon format. Never recycle disbanded IDs.
            SET @icon=1000100000+@id;
            IF @icon>1000999999 OR EXISTS(SELECT 1 FROM dbo.ClanList WHERE IconID=@icon)
               OR EXISTS(SELECT 1 FROM dbo.CL WHERE MIconCnt=@icon)
                THROW 51001, 'Clan icon ID collision or exhaustion', 1;
            UPDATE dbo.ClanList SET IconID=@icon WHERE ID=@id;
            -- The existing Bellatra reward and ranking code also reads CL.
            INSERT dbo.CL (ClanName,Note,NoteCnt,UserID,ClanZang,Flag,MemCnt,MIconCnt,
                RegiDate,LimitDate,DelActive,PFlag,KFlag,Cpoint,CWin,CFail,ClanMoney,CNFlag,SiegeMoney)
            VALUES (@name,'',0,@account,@character,0,1,@icon,GETDATE(),'20991231','0',0,0,0,0,0,0,0,0);
            UPDATE UserDB.dbo.CharacterInfo SET ClanID=@id,ClanPermission=1 WHERE ID=@actor;
        END
    END
    ELSE IF @clan IS NULL OR @expected<=0 OR (@action<>2 AND @id<>@expected)
        SET @error='Membership changed. Reopen the clan tab.';
    ELSE IF @action=2 -- Join. The target is the original inviter.
    BEGIN
        IF @id<>0 OR @otherClan IS NULL OR @otherClan<>@expected OR @peer<>@leader
            SET @error='This invitation is no longer valid.';
        ELSE IF @count>=100 SET @error='This clan is full.';
        ELSE UPDATE UserDB.dbo.CharacterInfo SET ClanID=@expected,ClanPermission=0 WHERE ID=@actor;
    END
    ELSE IF @action=3 -- Leave
    BEGIN
        IF @leader=@character SET @error='Transfer leadership or disband first.';
        ELSE UPDATE UserDB.dbo.CharacterInfo SET ClanID=0,ClanPermission=0,ClanLeaveDate=@now WHERE ID=@actor;
    END
    ELSE IF @leader<>@character SET @error='Only the clan leader can do that.';
    ELSE IF @action IN (4,5) AND (@otherClan IS NULL OR @otherClan<>@id OR @target=@actor)
        SET @error='Select another member of your clan.';
    ELSE IF @action=4 -- Kick
        UPDATE UserDB.dbo.CharacterInfo SET ClanID=0,ClanPermission=0,ClanLeaveDate=@now WHERE ID=@target;
    ELSE IF @action=5 -- Transfer
    BEGIN
        IF LEN(@otherAccount)>20 SET @error='Clan leader accounts must fit 20 characters.';
        ELSE
        BEGIN
            UPDATE dbo.ClanList SET ClanLeader=@peer,AccountName=@otherAccount WHERE ID=@id;
            UPDATE dbo.CL SET ClanZang=@peer,UserID=@otherAccount WHERE ClanName=@clan AND MIconCnt=@icon;
            UPDATE UserDB.dbo.CharacterInfo SET ClanPermission=IIF(ID=@target,1,0) WHERE ID IN (@actor,@target);
        END
    END
    ELSE IF @action=6 -- Disband
    BEGIN
        IF @count<>1 SET @error='Remove other members before disbanding.';
        ELSE IF EXISTS(SELECT 1 FROM dbo.ClanList WHERE ID=@id AND (BellatraGold>0 OR SiegeWarGold>0))
            SET @error='Collect your clan rewards before disbanding.';
        ELSE
        BEGIN
            UPDATE UserDB.dbo.CharacterInfo SET ClanID=0,ClanPermission=0,ClanLeaveDate=@now WHERE ID=@actor;
            DELETE dbo.CL WHERE ClanName=@clan AND MIconCnt=@icon;
            DELETE dbo.ClanList WHERE ID=@id;
        END
    END
    ELSE IF @action=7 -- Emblem
    BEGIN
        IF @pixels IS NULL OR DATALENGTH(@pixels)<>4096 SET @error='Invalid emblem size.';
        ELSE UPDATE dbo.ClanList SET Emblem=@pixels WHERE ID=@id;
    END

    IF @error='' AND @action IN (2,3,4)
    BEGIN
        SELECT @count=COUNT(*) FROM UserDB.dbo.CharacterInfo WHERE ClanID=@expected;
        UPDATE dbo.ClanList SET MembersCount=@count WHERE ID=@expected;
        UPDATE dbo.CL SET MemCnt=@count WHERE ClanName=@clan AND MIconCnt=@icon;
    END
    COMMIT;
    SELECT @error AS ErrorMessage;
END;
GO
