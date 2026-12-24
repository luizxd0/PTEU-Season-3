:ON ERROR EXIT
USE [master];
GO
IF DB_ID(N'ClanDB') IS NOT NULL THROW 51000, 'ClanDB already exists. Use a fresh SQL Server instance.', 1;
IF DB_ID(N'EventDB') IS NOT NULL THROW 51000, 'EventDB already exists. Use a fresh SQL Server instance.', 1;
IF DB_ID(N'GameDB') IS NOT NULL THROW 51000, 'GameDB already exists. Use a fresh SQL Server instance.', 1;
IF DB_ID(N'ItemDB') IS NOT NULL THROW 51000, 'ItemDB already exists. Use a fresh SQL Server instance.', 1;
IF DB_ID(N'LogDB') IS NOT NULL THROW 51000, 'LogDB already exists. Use a fresh SQL Server instance.', 1;
IF DB_ID(N'ServerDB') IS NOT NULL THROW 51000, 'ServerDB already exists. Use a fresh SQL Server instance.', 1;
IF DB_ID(N'SkillDBNew') IS NOT NULL THROW 51000, 'SkillDBNew already exists. Use a fresh SQL Server instance.', 1;
IF DB_ID(N'UserDB') IS NOT NULL THROW 51000, 'UserDB already exists. Use a fresh SQL Server instance.', 1;
GO
CREATE DATABASE [EventDB] COLLATE SQL_Latin1_General_CP1_CI_AS;
GO
USE [EventDB];
GO
:r .\db\EventDB.sql
GO
USE [master];
GO
CREATE DATABASE [GameDB] COLLATE SQL_Latin1_General_CP1_CI_AS;
GO
USE [GameDB];
GO
:r .\db\GameDB.sql
GO
USE [master];
GO
CREATE DATABASE [ItemDB] COLLATE Latin1_General_CI_AS;
GO
USE [ItemDB];
GO
:r .\db\ItemDB.sql
GO
USE [master];
GO
CREATE DATABASE [LogDB] COLLATE Latin1_General_CI_AS;
GO
USE [LogDB];
GO
:r .\db\LogDB.sql
GO
USE [master];
GO
CREATE DATABASE [ServerDB] COLLATE SQL_Latin1_General_CP1_CI_AS;
GO
USE [ServerDB];
GO
:r .\db\ServerDB.sql
GO
USE [master];
GO
CREATE DATABASE [SkillDBNew] COLLATE SQL_Latin1_General_CP1_CI_AS;
GO
USE [SkillDBNew];
GO
:r .\db\SkillDBNew.sql
GO
USE [master];
GO
CREATE DATABASE [UserDB] COLLATE Latin1_General_CI_AS;
GO
USE [UserDB];
GO
:r .\db\UserDB.sql
GO
USE [master];
GO
-- ChangeClan reads UserDB.dbo.CharacterInfo.
CREATE DATABASE [ClanDB] COLLATE Latin1_General_CI_AS;
GO
USE [ClanDB];
GO
:r .\db\ClanDB.sql
GO
USE [master];
GO
