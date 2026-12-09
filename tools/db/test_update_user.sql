/*
  Verifies that the exact UPDATE_USER_DATA call GameServer now sends (45
  positional arguments, in the order of sys.parameters) executes and writes the
  intended row, then rolls everything back.

  The literal values below mirror CDBAgent::UpdateUser for character sdfsdf:
  Karus, race 1, class 106, level 83, 292 free points, 100000 gold, zone 21.

  Run with:
    sqlcmd -S localhost\SQLEXPRESS -U ko_user -P **** -d KN_online -i tools/db/test_update_user.sql
*/
SET NOCOUNT ON;
BEGIN TRANSACTION;

DECLARE @item  binary(592) = CONVERT(binary(592), REPLICATE(0x00, 592));
DECLARE @skill varchar(10) = '-';

EXEC UPDATE_USER_DATA
    'sdfsdf',           -- 1  @strCharID
    1,                  -- 2  @bNation
    1,                  -- 3  @bRace
    106,                -- 4  @sClass
    0,                  -- 5  @nHair
    0,                  -- 6  @bRank
    0,                  -- 7  @bTitle
    83,                 -- 8  @bLevel
    0,                  -- 9  @bRebLevel
    1,                  -- 10 @iExp
    101,                -- 11 @nLoyalty
    0,                  -- 12 @bFace
    0,                  -- 13 @bCity
    0,                  -- 14 @sClanID
    0,                  -- 15 @bFame
    100,                -- 16 @sHp
    100,                -- 17 @sMp
    100,                -- 18 @sSp
    80,                 -- 19 @bStr
    65,                 -- 20 @bSta
    50,                 -- 21 @bDex
    50,                 -- 22 @bIntel
    50,                 -- 23 @bCha
    1,                  -- 24 @bAuthority
    292,                -- 25 @sPoints
    100000,             -- 26 @nCoins
    21,                 -- 27 @bZone
    -1,                 -- 28 @sBind
    81700,              -- 29 @iPosX
    43500,              -- 30 @iPosZ
    0,                  -- 31 @iPosY
    0,                  -- 32 @dwTime
    0,                  -- 33 @sQuestCount
    @skill,             -- 34 @strSkill
    @item,              -- 35 @strItem
    @item,              -- 36 @strItemEx
    @item,              -- 37 @strSerial
    @item,              -- 38 @strQuest
    @item,              -- 39 @strQuestUse
    @item,              -- 40 @strRebStats
    0,                  -- 41 @nMannerPoint
    0,                  -- 42 @nLoyaltyMonthly
    '-',                -- 43 @strMemo
    120,                -- 44 @sGenieTime
    ''                  -- 45 @strGenieOptions

SELECT strUserID, [Level], Points, Authority, Gold, Zone, Bind, Strong, Sta, Dex, Intel, Cha
FROM USERDATA WHERE strUserID = 'sdfsdf';

ROLLBACK TRANSACTION;
