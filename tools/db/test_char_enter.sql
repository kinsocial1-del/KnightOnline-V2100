/*
  Runs, one at a time, everything CDBAgent does when a character is picked
  (ReqSelectCharacter -> LoadUserData / LoadWarehouseData /
  LoadPremiumServiceUser / LoadSavedMagic), plus the 45 argument save, so a
  type or argument mismatch shows up here with the procedure's own name instead
  of as a generic "Invalid precision value" from the server.

  Everything runs inside a transaction that is rolled back.
*/
SET NOCOUNT ON;
BEGIN TRANSACTION;

DECLARE @account varchar(21) = 'test';
DECLARE @char    varchar(21) = 'sdfsdf';

PRINT '--- LOAD_USER_DATA ---';
EXEC LOAD_USER_DATA @account, @char;

PRINT '--- LOAD_WAREHOUSE_DATA (inline SELECT) ---';
SELECT nMoney, WarehouseData, strSerial FROM WAREHOUSE WHERE strAccountID = @account;

PRINT '--- LOAD_PREMIUM_SERVICE_USER ---';
EXEC LOAD_PREMIUM_SERVICE_USER @account;

PRINT '--- USER_SAVED_MAGIC (inline SELECT) ---';
SELECT nSkill1, nDuring1, nSkill2, nDuring2, nSkill3, nDuring3, nSkill4, nDuring4, nSkill5, nDuring5,
       nSkill6, nDuring6, nSkill7, nDuring7, nSkill8, nDuring8, nSkill9, nDuring9, nSkill10, nDuring10
FROM USER_SAVED_MAGIC WHERE strCharID = @char;

PRINT '--- LOAD_RENTAL_DATA ---';
EXEC LOAD_RENTAL_DATA @account;

PRINT '--- UPDATE_USER_DATA (45 args, as sent by CDBAgent::UpdateUser) ---';
DECLARE @item binary(592) = CONVERT(binary(592), REPLICATE(0x00, 592));
EXEC UPDATE_USER_DATA
    'sdfsdf', 1, 1, 106, 0, 0, 0, 83, 0, 1, 101, 0, 0, 0, 0, 100, 100, 100,
    80, 65, 50, 50, 50, 1, 292, 100000, 21, -1, 81700, 43500, 0, 0, 0,
    '-', @item, @item, @item, @item, @item, @item,
    0, 0, '-', 120, '';

PRINT '--- UPDATE_SAVED_MAGIC (21 args) ---';
EXEC UPDATE_SAVED_MAGIC 'sdfsdf', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0;

PRINT '--- done, rolling back ---';
ROLLBACK TRANSACTION;
