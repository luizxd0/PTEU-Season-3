SET XACT_ABORT ON;
BEGIN TRANSACTION;
UPDATE dbo.QuestList SET
 Description=REPLACE(REPLACE(Description,'Return to your Skill Master at Age 3. If the weapon is missing, log in again with Part 2 active.','At Age 3, return to your Skill Master.'),'45 Titans in Oasis.','45 Titans in Oasis or Battlefield of the Ancients.'),
 ProgressText=REPLACE(REPLACE(ProgressText,'Return to your Skill Master at Age 3. If the weapon is missing, log in again with Part 2 active.','At Age 3, return to your Skill Master.'),'45 Titans in Oasis.','45 Titans in Oasis or Battlefield of the Ancients.'),
 ShortDescription='Equip your trial weapon. Check the Q icon for your current target, hunting area and remaining kills.'
WHERE ID IN(5041,5051) AND Description LIKE '%45 Titans in Oasis.%' AND ProgressText LIKE '%45 Titans in Oasis.%';
IF @@ROWCOUNT<>2 THROW 50110,'Unexpected directions',1;
IF EXISTS (SELECT 1 FROM dbo.QuestList WHERE ID IN (5041,5051) AND (LEN(Description)>511 OR LEN(ProgressText)>511)) THROW 50111,'Quest description too long',1;
COMMIT;
SELECT ID,LEN(Description) AS Length,ShortDescription,CHARINDEX('Battlefield of the Ancients',ProgressText) AS AlternateMap FROM dbo.QuestList WHERE ID IN(5041,5051);

