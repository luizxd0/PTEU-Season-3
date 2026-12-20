:ON ERROR EXIT
SET XACT_ABORT ON;
USE [GameDB];
BEGIN TRANSACTION;
GO
:r .\db\migrations\Tier4MasterTrial.sql
GO
USE [UserDB];
GO
:r .\db\migrations\Tier4Arena.sql
GO
COMMIT TRANSACTION;
GO
