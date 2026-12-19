CREATE TABLE dbo.[AccountLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [IP] varchar(50) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [LogID] int NOT NULL,
    [Description] varchar(512) NOT NULL,
    [Date] varchar(64) NOT NULL,
    [ServerID] int NOT NULL CONSTRAINT [DF_AccountLog_ServerID] DEFAULT ((0)),
    CONSTRAINT [PK_AccountLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[AgingRecovery] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [CharacterID] int NOT NULL,
    [Date] datetime NOT NULL,
    [ItemName] varchar(32) NOT NULL,
    [AgeNumber] int NOT NULL,
    [Code1] int NOT NULL,
    [Code2] int NOT NULL,
    [DateRecovered] datetime NULL,
    CONSTRAINT [PK_AgingRecovery] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[BellatraRewardLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [Name] varchar(32) NOT NULL,
    [ItemName] varchar(32) NOT NULL,
    [Quantity] int NOT NULL,
    [Date] datetime NOT NULL,
    CONSTRAINT [PK_BellatraRewardLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[CharacterLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [IP] varchar(50) NOT NULL,
    [AccountName] varchar(50) NOT NULL,
    [LogID] int NOT NULL,
    [Description] varchar(256) NOT NULL,
    [Date] varchar(50) NOT NULL,
    [ServerID] int NOT NULL,
    CONSTRAINT [PK_CharacterLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[CheatLog] (
    [ID] bigint IDENTITY(1,1) NOT NULL,
    [IP] varchar(20) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [Action] int NOT NULL CONSTRAINT [DF_CheatLog_Action] DEFAULT ((0)),
    [LogID] int NOT NULL,
    [Description] varchar(256) NOT NULL,
    [Date] varchar(50) NOT NULL,
    [ServerID] int NOT NULL,
    CONSTRAINT [PK_CheatLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[CoinLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [Description] varchar(256) NOT NULL,
    [Date] datetime NOT NULL,
    CONSTRAINT [PK_CoinLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[Disconnects] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [IP] varchar(32) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [NetServer] int NOT NULL,
    [KeepAlive] int NOT NULL,
    [ServerType] varchar(32) NOT NULL,
    [Location] varchar(128) NOT NULL,
    [ReturnAddress] varchar(32) NOT NULL,
    [ReturnAddressCall] varchar(32) NOT NULL,
    [Date] datetime NOT NULL,
    CONSTRAINT [PK_Disconnects] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[EventLog] (
    [CharacterID] int NOT NULL,
    [CharacterName] varchar(32) NOT NULL,
    [EventType] int NOT NULL,
    [Value1] int NOT NULL,
    [Value2] int NOT NULL,
    [Value3] int NOT NULL,
    [Value4] int NOT NULL,
    [Date] datetime NOT NULL
);
GO
CREATE TABLE dbo.[FuryArenaLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [Description] varchar(256) NOT NULL,
    [Date] datetime NOT NULL,
    CONSTRAINT [PK_FuryArenaLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[GoldLog] (
    [ID] bigint IDENTITY(1,1) NOT NULL,
    [AccountName] nvarchar(50) NOT NULL,
    [Where] int NOT NULL,
    [Gold] int NOT NULL,
    [InventoryGold] int NOT NULL,
    [Str] varchar(200) NOT NULL,
    [Date] varchar(50) NOT NULL,
    [IsGameServer] int NOT NULL,
    CONSTRAINT [PK_GoldLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[InventoryItemLog] (
    [ID] bigint IDENTITY(1,1) NOT NULL,
    [UserID] varchar(32) NOT NULL,
    [CharName] varchar(32) NOT NULL,
    [Action] int NOT NULL,
    [ItemName] varchar(32) NOT NULL,
    [ItemID] int NOT NULL,
    [Code1] int NOT NULL,
    [Code2] int NOT NULL,
    [Date] varchar(50) NOT NULL,
    CONSTRAINT [PK_InventoryItemLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[ItemCreateLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [ItemID] int NOT NULL,
    [Code1] int NOT NULL,
    [Code2] int NOT NULL,
    [Item] binary(532) NOT NULL,
    [Date] datetime NOT NULL,
    CONSTRAINT [PK_ItemCreateLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[ItemLog] (
    [ID] bigint IDENTITY(1,1) NOT NULL,
    [IP] varchar(20) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [LogID] int NOT NULL,
    [Description] varchar(256) NOT NULL,
    [Code1] int NOT NULL,
    [Code2] int NOT NULL,
    [Date] varchar(50) NOT NULL,
    [ServerID] int NOT NULL,
    CONSTRAINT [PK_ItemLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[MutePlayerLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [CharacterName] varchar(32) NOT NULL,
    [UnixMuteStart] int NOT NULL,
    [UnixMuteEnd] int NOT NULL,
    [MuteCount] int NOT NULL,
    [MuteReason] varchar(50) NOT NULL,
    [MutedBy] varchar(32) NOT NULL,
    CONSTRAINT [PK_MutePlayerLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[OnlineRewardLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [Name] varchar(32) NOT NULL,
    [ItemName] varchar(32) NOT NULL,
    [Quantity] int NOT NULL,
    [Date] datetime NOT NULL,
    CONSTRAINT [PK_OnlineRewardLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[PostBoxLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [IP] varchar(30) NOT NULL,
    [AccountName] varchar(32) NOT NULL,
    [LogID] int NOT NULL,
    [Description] varchar(256) NOT NULL,
    [Date] varchar(50) NOT NULL,
    [ServerID] int NOT NULL,
    CONSTRAINT [PK_PostBoxLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[RegisterLog] (
    [account_name] varchar(50) NULL,
    [ip_address] varchar(50) NULL CONSTRAINT [DF__RegisterL__ip_ad__6EF57B66] DEFAULT (NULL),
    [log_date] varchar(50) NULL CONSTRAINT [DF__RegisterL__log_d__6FE99F9F] DEFAULT (NULL),
    [email] varchar(128) NULL CONSTRAINT [DF__RegisterL__email__70DDC3D8] DEFAULT (NULL),
    [password] varchar(50) NULL CONSTRAINT [DF__RegisterL__passw__71D1E811] DEFAULT (NULL)
);
GO
CREATE TABLE dbo.[ServerLog] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [Type] tinyint NOT NULL,
    [Server] tinyint NOT NULL,
    [Message] varchar(150) NOT NULL,
    [UnixTime] int NOT NULL,
    [Date] datetime NOT NULL,
    CONSTRAINT [PK_ServerLog] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[UsersOnlineRecord] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [UsersOnlineSubServer1] int NOT NULL,
    [UsersOnlineSubServer2] int NOT NULL,
    [UsersOnlineSubServer3] int NOT NULL,
    [TotalUsersOnline] int NOT NULL,
    [Date] datetime NOT NULL,
    CONSTRAINT [PK_UsersOnlineRecord] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[WarehouseLog] (
    [ID] bigint IDENTITY(1,1) NOT NULL,
    [UserID] varchar(32) NOT NULL,
    [CharName] varchar(32) NOT NULL,
    [Action] int NOT NULL,
    [ItemName] varchar(32) NOT NULL CONSTRAINT [DF_WarehouseLog_ItemName] DEFAULT ('Unknown'),
    [ItemID] int NOT NULL,
    [Code1] int NOT NULL,
    [Code2] int NOT NULL,
    [Date] varchar(50) NOT NULL,
    CONSTRAINT [PK_WarehouseLog] PRIMARY KEY CLUSTERED ([ID])
);
GO

CREATE PROCEDURE dbo.CleanUpOldLogs
AS
BEGIN
    SET NOCOUNT ON;

    DECLARE @Month date = DATEADD(month, -1, CONVERT(date, GETDATE()));
    DECLARE @ThreeMonths date = DATEADD(month, -3, CONVERT(date, GETDATE()));
    DECLARE @FiveMonths date = DATEADD(month, -5, CONVERT(date, GETDATE()));

    DELETE FROM dbo.Disconnects WHERE [Date] < @Month;
    DELETE FROM dbo.ItemCreateLog WHERE [Date] < @Month;
    DELETE FROM dbo.ItemLog WHERE COALESCE(TRY_CONVERT(date,[Date],1),TRY_CONVERT(date,[Date],120),TRY_CONVERT(date,[Date],100)) < @Month;
    DELETE FROM dbo.GoldLog WHERE COALESCE(TRY_CONVERT(date,[Date],1),TRY_CONVERT(date,[Date],120),TRY_CONVERT(date,[Date],100)) < @Month;
    DELETE FROM dbo.ServerLog WHERE [Date] < @Month;

    DELETE FROM dbo.WarehouseLog WHERE COALESCE(TRY_CONVERT(date,[Date],1),TRY_CONVERT(date,[Date],120),TRY_CONVERT(date,[Date],100),TRY_PARSE([Date] AS date USING 'pt-BR')) < @ThreeMonths;
    DELETE FROM dbo.CheatLog WHERE COALESCE(TRY_CONVERT(date,[Date],1),TRY_CONVERT(date,[Date],120),TRY_CONVERT(date,[Date],100)) < @ThreeMonths;
    DELETE FROM dbo.CharacterLog WHERE COALESCE(TRY_CONVERT(date,[Date],1),TRY_CONVERT(date,[Date],120),TRY_CONVERT(date,[Date],100)) < @ThreeMonths;
    DELETE FROM dbo.AccountLog WHERE COALESCE(TRY_CONVERT(date,[Date],1),TRY_CONVERT(date,[Date],120),TRY_CONVERT(date,[Date],100)) < @ThreeMonths;

    DELETE FROM dbo.CoinLog WHERE [Date] < @FiveMonths;
    DELETE FROM dbo.OnlineRewardLog WHERE [Date] < @FiveMonths;
END;

GO
