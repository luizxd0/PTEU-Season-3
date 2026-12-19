CREATE TABLE dbo.[BellatraMonster] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [Round] int NOT NULL,
    [Monster1] varchar(32) NOT NULL,
    [Count1] int NOT NULL,
    [Monster2] varchar(32) NOT NULL,
    [Count2] int NOT NULL,
    [Monster3] varchar(32) NOT NULL,
    [Count3] int NOT NULL,
    [Monster4] varchar(32) NOT NULL,
    [Count4] int NOT NULL,
    [Boss] varchar(32) NOT NULL,
    [BossAppear] int NOT NULL,
    [ViewSight] int NOT NULL,
    [StartRound] int NOT NULL,
    [Gold] int NOT NULL,
    [DelayRound] int NOT NULL,
    [PercentMonsters] int NOT NULL,
    [MaxMonsters] int NOT NULL,
    CONSTRAINT [PK_BellatraMonster] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[BellatraMonsterDebugMode] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [Round] int NOT NULL,
    [Monster1] varchar(32) NOT NULL,
    [Count1] int NOT NULL,
    [Monster2] varchar(32) NOT NULL,
    [Count2] int NOT NULL,
    [Monster3] varchar(32) NOT NULL,
    [Count3] int NOT NULL,
    [Monster4] varchar(32) NOT NULL,
    [Count4] int NOT NULL,
    [Boss] varchar(32) NOT NULL,
    [BossAppear] int NOT NULL,
    [ViewSight] int NOT NULL,
    [StartRound] int NOT NULL,
    [Gold] int NOT NULL,
    [DelayRound] int NOT NULL,
    [PercentMonsters] int NOT NULL,
    [MaxMonsters] int NOT NULL,
    CONSTRAINT [PK_BellatraMonsterDebugMode] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[FuryArenaRewardTracker] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [FuryEventID] int NOT NULL,
    [CharacterID] int NOT NULL,
    CONSTRAINT [PK_FuryArenaRewardTracker] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[WantedMoriphDrops] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [CharID] int NOT NULL,
    [MapID] int NOT NULL,
    [ItemName] varchar(32) NOT NULL,
    [UnixTime] int NOT NULL,
    CONSTRAINT [PK_WantedMoriphDrops] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[WantedMoriphKills] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [CharID] int NOT NULL,
    [MapID] int NOT NULL,
    [UnixTime] int NOT NULL,
    CONSTRAINT [PK_WantedMoriphKills] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[WantedWolfDrops] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [CharID] int NOT NULL,
    [MapID] int NOT NULL,
    [ItemName] varchar(32) NOT NULL,
    [UnixTime] int NOT NULL,
    CONSTRAINT [PK_WantedWolfDrops] PRIMARY KEY CLUSTERED ([ID])
);
GO
CREATE TABLE dbo.[WantedWolfKills] (
    [ID] int IDENTITY(1,1) NOT NULL,
    [CharID] int NOT NULL,
    [MapID] int NOT NULL,
    [UnixTime] int NOT NULL,
    CONSTRAINT [PK_WantedWolfKills] PRIMARY KEY CLUSTERED ([ID])
);
GO
SET IDENTITY_INSERT dbo.[BellatraMonster] ON;
INSERT INTO dbo.[BellatraMonster] ([ID],[Round],[Monster1],[Count1],[Monster2],[Count2],[Monster3],[Count3],[Monster4],[Count4],[Boss],[BossAppear],[ViewSight],[StartRound],[Gold],[DelayRound],[PercentMonsters],[MaxMonsters]) VALUES
(25,1,N'Head Cutter_SOD',20,N'Skeleton Knight_SOD',20,N'Skeleton Ranger_SOD',20,N'Slaughter_SOD',20,N'Vega Demir_SOD',20,300,6,0,10,70,20),
(26,2,N'Avelisk-S_SOD',20,N'Cyclops Knight_SOD',20,N'Evil Plant_SOD',20,N'BeEvil_SOD',20,N'Vermun Actarum_SOD',20,300,8,0,10,70,20),
(27,3,N'Illusion Knight_SOD',20,N'Mummy_SOD',20,N'Figon_SOD',20,N'Horropion_SOD',20,N'Bloody Rose_SOD',20,300,10,0,10,70,20),
(28,4,N'Witch_SOD',20,N'Nightmare_SOD',20,N'Stone Giant_SOD',20,N'Stone Golem_SOD',20,N'Doom Lord_SOD',20,300,12,0,15,70,20),
(29,5,N'Typhoon_SOD',20,N'Mummy Lord_SOD',20,N'Strider_SOD',20,N'Succubus_SOD',20,N'STYX Archon_SOD',20,300,14,0,10,70,20),
(30,6,N'Chain Golem_SOD',20,N'D-Machine_SOD',20,N'Mountain_SOD',20,N'Iron Fist_SOD',20,N'RaSha_SOD',20,300,17,0,10,70,20),
(31,7,N'Ice Goblin_SOD',20,N'Ice Golem_SOD',20,N'Cyclops Warrior_SOD',20,N'Incubus Summoner_SOD',20,N'Chaos Cara Queen_SOD',20,300,20,0,15,70,15),
(32,8,N'Dark Mage_SOD',20,N'Dark Phalanx_SOD',20,N'Hell Hound_SOD',20,N'Dark Guard_SOD',20,N'Darkness_SOD',20,300,23,0,10,70,15);
GO
SET IDENTITY_INSERT dbo.[BellatraMonster] OFF;
GO
SET IDENTITY_INSERT dbo.[BellatraMonsterDebugMode] ON;
INSERT INTO dbo.[BellatraMonsterDebugMode] ([ID],[Round],[Monster1],[Count1],[Monster2],[Count2],[Monster3],[Count3],[Monster4],[Count4],[Boss],[BossAppear],[ViewSight],[StartRound],[Gold],[DelayRound],[PercentMonsters],[MaxMonsters]) VALUES
(25,1,N'Head Cutter_SOD',20,N'Skeleton Knight_SOD',20,N'Skeleton Ranger_SOD',20,N'Slaughter_SOD',20,N'Vega Demir_SOD',20,300,6,0,10,70,20),
(26,2,N'Avelisk-S_SOD',20,N'Cyclops Knight_SOD',20,N'Evil Plant_SOD',20,N'BeEvil_SOD',20,N'Vermun Actarum_SOD',20,300,7,0,10,70,20),
(27,3,N'Illusion Knight_SOD',20,N'Mummy_SOD',20,N'Figon_SOD',20,N'Horropion_SOD',20,N'Bloody Rose_SOD',20,300,8,0,10,70,20),
(28,4,N'Witch_SOD',20,N'Nightmare_SOD',20,N'Stone Giant_SOD',20,N'Stone Golem_SOD',20,N'Doom Lord_SOD',20,300,9,0,15,70,20),
(29,5,N'Typhoon_SOD',20,N'Mummy Lord_SOD',20,N'Strider_SOD',20,N'Succubus_SOD',20,N'STYX Archon_SOD',20,300,10,0,10,70,20),
(30,6,N'Chain Golem_SOD',20,N'D-Machine_SOD',20,N'Mountain_SOD',20,N'Iron Fist_SOD',20,N'RaSha_SOD',20,300,11,0,10,70,20),
(31,7,N'Ice Goblin_SOD',20,N'Ice Golem_SOD',20,N'Cyclops Warrior_SOD',20,N'Incubus Summoner_SOD',20,N'Chaos Cara Queen_SOD',20,300,12,0,15,70,15),
(32,8,N'Dark Mage_SOD',20,N'Dark Phalanx_SOD',20,N'Hell Hound_SOD',20,N'Dark Guard_SOD',20,N'Darkness_SOD',20,300,13,0,10,70,15);
GO
SET IDENTITY_INSERT dbo.[BellatraMonsterDebugMode] OFF;
GO
