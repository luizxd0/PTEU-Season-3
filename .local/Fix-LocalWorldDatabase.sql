USE [GameDB];
GO
IF COL_LENGTH(N'dbo.QuestRewardList', N'ASMQuestBit') IS NULL
BEGIN
    ALTER TABLE dbo.QuestRewardList
        ADD ASMQuestBit int NOT NULL CONSTRAINT DF_QuestRewardList_ASMQuestBit DEFAULT (0);

    EXEC sys.sp_executesql N'
        UPDATE dbo.QuestRewardList
        SET ASMQuestBit = CASE QuestID
            WHEN 4000 THEN 1 WHEN 4010 THEN 2 WHEN 4020 THEN 4 WHEN 4030 THEN 8
            WHEN 4050 THEN 16 WHEN 4060 THEN 32 WHEN 4044 THEN 64 WHEN 4072 THEN 128
        END
        WHERE QuestID IN (4000,4010,4020,4030,4044,4050,4060,4072);';
END;
GO
IF COL_LENGTH(N'dbo.QuestList', N'QuestBookStartText') IS NULL
    ALTER TABLE dbo.QuestList ADD QuestBookStartText AS ([Description]);
IF COL_LENGTH(N'dbo.QuestList', N'QuestBookTipText') IS NULL
    ALTER TABLE dbo.QuestList ADD QuestBookTipText AS ([ProgressText]);
IF COL_LENGTH(N'dbo.QuestList', N'QuestBookEndText') IS NULL
    ALTER TABLE dbo.QuestList ADD QuestBookEndText AS ([ConclusionText]);
GO
USE [LogDB];
GO
ALTER PROCEDURE dbo.CleanUpOldLogs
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
