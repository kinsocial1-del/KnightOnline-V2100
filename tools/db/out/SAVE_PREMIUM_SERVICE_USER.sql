
CREATE PROCEDURE [dbo].[SAVE_PREMIUM_SERVICE_USER]
@strAccountID char(20),
@bInUse tinyint,
@strPremium binary(30)
AS

UPDATE ACCOUNT_PREMIUM 
SET bInUse = @bInUse, 
	strPremium = @strPremium 
WHERE strAccountID = @strAccountID

