-- The bundled quest loader reuses the previous row for SQL NULL strings.
-- Explicit empty strings prevent rank-up quest 5000 from inheriting Avelisk-S kills.
USE GameDB;
SET XACT_ABORT ON;
BEGIN TRANSACTION;
UPDATE dbo.QuestList SET MonsterID = '' WHERE ID = 5000 AND MonsterID IS NULL;
UPDATE dbo.QuestRewardList SET MonsterQuantities = '' WHERE QuestID = 5000 AND MonsterQuantities IS NULL;
COMMIT TRANSACTION;
-- Reload NPC quests on both servers and reconnect the client to refresh cached objectives.
-- Original values for both changed fields were SQL NULL.