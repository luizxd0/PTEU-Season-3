-- Run inside the installer's transaction with both hosts stopped.
IF (SELECT COUNT(*) FROM dbo.QuestList WHERE ID IN (5040,5050) AND AutoStartQuestID=ID+1 AND RequiredItems='qt106')<>2
    THROW 50000,'Unexpected Vamp quest sequence',1;
IF (SELECT COUNT(*) FROM dbo.QuestList WHERE ID IN (5041,5051) AND RequiredQuestIDs=CONVERT(varchar(10),ID-1) AND MainQuestID=0 AND ISNULL(MonsterID,'')='')<>2
    THROW 50001,'Unexpected Part 2 prerequisites',1;
IF (SELECT COUNT(*) FROM dbo.QuestRewardList WHERE QuestID IN (5041,5051) AND ExtraRewardType='12' AND ExtraRewardValues='2')<>2
    THROW 50002,'Missing rank reward',1;
UPDATE dbo.QuestRewardList SET ExtraRewardType='',ExtraRewardValues=''
 WHERE QuestID IN (5040,5050) AND ExtraRewardType='13' AND ExtraRewardValues='0' AND RequiredDropQuantities='3';
IF @@ROWCOUNT<>2 THROW 50003,'Unexpected weapon reward',1;
UPDATE dbo.QuestList SET
 ShortDescription='Hunt Minigue Silver in Navisko at night for 3 Vamps.',
 Description='Hunt Minigue Silver in Navisko at night for 3 Vamp sheltoms. Return to your Skill Master with all three to begin the weapon trial.',
 ProgressText='Collect 3 Vamps from Minigue Silver in Navisko at night.',
 ConclusionText='Start Part 2 to receive your quest weapon.'
WHERE ID IN (5040,5050);

DECLARE @line varchar(2)=CHAR(13)+CHAR(10);
DECLARE @melee varchar(160)='30 Bargons in Forgotten Land, 40 Skeleton Warriors in Dungeon 1, then 50 Head Cutters in Oasis or Dungeon 1.';
DECLARE @ranged varchar(160)='25 Armored Beetles in Forgotten Land, 35 Skeleton Rangers in Oasis, then 45 Titans in Oasis.';
DECLARE @caster varchar(160)='Kill any 50 monsters in Forgotten Land, 70 in Oasis, then 100 in Dungeon 1 (Ancient Prison 1F).';
DECLARE @end varchar(200)='Return to your Skill Master at Age 3. If the weapon is missing, log in again with Part 2 active.';
DECLARE @temp varchar(800)='Equip your quest weapon. Hunt these targets in order.'+@line+
 'Fighter, Mechanician, Pikeman and Assassin - '+@melee+@line+'Archer - '+@ranged+@line+@end;
DECLARE @mor varchar(800)='Equip your quest weapon. Hunt these targets in order.'+@line+
 'Knight - '+@melee+@line+'Atalanta - '+@ranged+@line+'Priestess, Magician and Shaman - '+@caster+@line+@end;
UPDATE dbo.QuestList SET
 ShortDescription=CASE ID WHEN 5041 THEN 'Melee - 30 Bargons (Forgotten Land), 40 Skeleton Warriors (Dungeon 1), 50 Head Cutters (Oasis). Archer - Forgotten Land, Oasis.'
 ELSE 'Knight - Forgotten Land, Dungeon 1, Oasis. Atalanta - Forgotten Land, Oasis. Magic - 50 Forgotten Land, 70 Oasis, 100 Dungeon 1' END,
 Description=CASE ID WHEN 5041 THEN @temp ELSE @mor END,
 ProgressText=CASE ID WHEN 5041 THEN @temp ELSE @mor END,
 ConclusionText='Your quest weapon reached Age 3. You have earned Tier 3!'
WHERE ID IN (5041,5051);
IF @@ROWCOUNT<>2 THROW 50004,'Missing weapon trial',1;
