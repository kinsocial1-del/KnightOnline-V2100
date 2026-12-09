-- DELETE_CHAR was never present in this KN_online restore, so every in-game
-- character deletion failed with "Could not find stored procedure 'DELETE_CHAR'".
-- The GameServer calls it as:
--     {? = CALL DELETE_CHAR(?, <slot>, ?, ?)}
-- with (account, slot index, character id, social number) and treats a return
-- value of 1 as success (CUser::ReqDeleteChar / CGameProcCharacterSelect
-- MsgRecv_DeleteChr only accept 0x01).
IF OBJECT_ID('DELETE_CHAR') IS NOT NULL
    DROP PROCEDURE DELETE_CHAR;
GO

CREATE PROCEDURE [dbo].[DELETE_CHAR]
    @strAccountID char(21),
    @bCharIndex   tinyint,
    @strCharID    char(21),
    @strSocNo     varchar(20)
AS
BEGIN
    SET NOCOUNT ON

    DECLARE @szSlotCharID char(21), @sKnights smallint

    -- The slot must belong to this account and hold exactly this character.
    SELECT @szSlotCharID = CASE @bCharIndex
                               WHEN 1 THEN strCharID1
                               WHEN 2 THEN strCharID2
                               WHEN 3 THEN strCharID3
                               WHEN 4 THEN strCharID4
                           END
    FROM ACCOUNT_CHAR
    WHERE strAccountID = @strAccountID

    IF @szSlotCharID IS NULL OR RTRIM(@szSlotCharID) <> RTRIM(@strCharID)
        RETURN 0

    SELECT @sKnights = Knights
    FROM USERDATA
    WHERE strUserID = @strCharID

    IF @sKnights IS NULL
        RETURN 0

    -- A character that is in a clan cannot be deleted.
    IF @sKnights <> 0
        RETURN 2

    BEGIN TRAN

    DELETE FROM USER_SAVED_MAGIC        WHERE strCharID = @strCharID
    DELETE FROM USERDATA_SKILLSHORTCUT  WHERE strCharID = @strCharID
    DELETE FROM USER_RENTAL_ITEM        WHERE strUserID = @strCharID
    DELETE FROM SEALED_ITEMS            WHERE strUserID = @strCharID
    DELETE FROM USER_DAILY_OP           WHERE strUserID = @strCharID
    DELETE FROM USER_ACHIEVE            WHERE strUserID = @strCharID
    DELETE FROM USERQUESTS              WHERE strUserID = @strCharID
    DELETE FROM FRIEND_LIST             WHERE strUserID = @strCharID
    DELETE FROM CURRENTUSER             WHERE strCharID = @strCharID
    DELETE FROM DELLOS_TAX              WHERE strCharID = @strCharID
    DELETE FROM KING_BALLOT_BOX         WHERE strCharID = @strCharID
    DELETE FROM USERDATA                WHERE strUserID = @strCharID

    -- Close the gap so the three character slots the client reads stay packed.
    IF @bCharIndex = 1
        UPDATE ACCOUNT_CHAR
        SET strCharID1 = strCharID2, strCharID2 = strCharID3,
            strCharID3 = strCharID4, strCharID4 = NULL,
            bCharNum = CASE WHEN bCharNum > 0 THEN bCharNum - 1 ELSE 0 END
        WHERE strAccountID = @strAccountID
    ELSE IF @bCharIndex = 2
        UPDATE ACCOUNT_CHAR
        SET strCharID2 = strCharID3, strCharID3 = strCharID4, strCharID4 = NULL,
            bCharNum = CASE WHEN bCharNum > 0 THEN bCharNum - 1 ELSE 0 END
        WHERE strAccountID = @strAccountID
    ELSE IF @bCharIndex = 3
        UPDATE ACCOUNT_CHAR
        SET strCharID3 = strCharID4, strCharID4 = NULL,
            bCharNum = CASE WHEN bCharNum > 0 THEN bCharNum - 1 ELSE 0 END
        WHERE strAccountID = @strAccountID
    ELSE IF @bCharIndex = 4
        UPDATE ACCOUNT_CHAR
        SET strCharID4 = NULL,
            bCharNum = CASE WHEN bCharNum > 0 THEN bCharNum - 1 ELSE 0 END
        WHERE strAccountID = @strAccountID

    COMMIT TRAN

    RETURN 1
END
GO
