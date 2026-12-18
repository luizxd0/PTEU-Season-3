SET XACT_ABORT ON;
BEGIN TRANSACTION;
IF (SELECT COUNT(*) FROM dbo.QuestList WHERE ID IN (5040,5050) AND RequiredItems='qt106') <> 2
    THROW 50001, 'Unexpected Vamp quest requirements.', 1;
IF (SELECT COUNT(*) FROM dbo.QuestRewardList WHERE QuestID IN (5040,5050) AND RequiredDropQuantities='3') <> 2
    THROW 50002, 'Unexpected Vamp item quantities.', 1;
UPDATE dbo.QuestList SET MonsterID='' WHERE ID IN (5040,5041,5050,5051) AND MonsterID IS NULL;
UPDATE dbo.QuestRewardList SET MonsterQuantities='' WHERE QuestID IN (5040,5041,5050,5051) AND MonsterQuantities IS NULL;
UPDATE cq SET MonsterCount=''
FROM UserDB.dbo.CharacterQuest cq
JOIN dbo.QuestList q ON q.ID=cq.QuestID
WHERE cq.QuestID IN (5040,5041,5050,5051) AND cq.EndDate IS NULL
  AND ISNULL(q.MonsterID,'')='' AND ISNULL(cq.MonsterCount,'')<>'';
UPDATE cq SET ItemCount=''
FROM UserDB.dbo.CharacterQuest cq
JOIN dbo.QuestList q ON q.ID=cq.QuestID
WHERE cq.QuestID IN (5041,5051) AND cq.EndDate IS NULL
  AND ISNULL(q.RequiredItems,'')='' AND ISNULL(cq.ItemCount,'')<>'';
COMMIT TRANSACTION;
SELECT q.ID,q.Name,q.RequiredItems,r.RequiredDropQuantities,
CASE WHEN q.MonsterID='' AND r.MonsterQuantities='' THEN 'No monster kill objective' ELSE 'Unexpected objective' END AS Objective
FROM dbo.QuestList q JOIN dbo.QuestRewardList r ON r.QuestID=q.ID WHERE q.ID IN (5040,5050);
SELECT QuestID,CharacterName,MonsterCount,ItemCount FROM UserDB.dbo.CharacterQuest
WHERE QuestID IN (5040,5041,5050,5051) AND EndDate IS NULL;