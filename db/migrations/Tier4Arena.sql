CREATE OR ALTER PROCEDURE dbo.Tier4TrialAction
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
