SET NOCOUNT ON;

PRINT '=== UPDATE_USER_DATA parameters ===';
SELECT CAST(p.parameter_id AS varchar(4)) + ' ' + p.name + ' ' +
       TYPE_NAME(p.user_type_id) +
       CASE WHEN TYPE_NAME(p.user_type_id) LIKE '%char%' OR TYPE_NAME(p.user_type_id) LIKE '%binary%'
            THEN '(' + CAST(p.max_length AS varchar(10)) + ')' ELSE '' END +
       CASE WHEN p.is_output = 1 THEN ' OUTPUT' ELSE '' END
FROM sys.parameters p
WHERE p.object_id = OBJECT_ID('UPDATE_USER_DATA')
ORDER BY p.parameter_id;

PRINT '=== LOAD_PREMIUM_SERVICE_USER parameters ===';
SELECT CAST(p.parameter_id AS varchar(4)) + ' ' + p.name + ' ' +
       TYPE_NAME(p.user_type_id) +
       CASE WHEN TYPE_NAME(p.user_type_id) LIKE '%char%' OR TYPE_NAME(p.user_type_id) LIKE '%binary%'
            THEN '(' + CAST(p.max_length AS varchar(10)) + ')' ELSE '' END +
       CASE WHEN p.is_output = 1 THEN ' OUTPUT' ELSE '' END
FROM sys.parameters p
WHERE p.object_id = OBJECT_ID('LOAD_PREMIUM_SERVICE_USER')
ORDER BY p.parameter_id;

PRINT '=== existence check ===';
SELECT t.name, CASE WHEN OBJECT_ID(t.name) IS NULL THEN 'MISSING' ELSE 'present' END
FROM (VALUES ('DELETE_CHAR'), ('UPDATE_PERSONAL_RANK'), ('UPDATE_USER_DATA'),
             ('LOAD_PREMIUM_SERVICE_USER'), ('SAVE_PREMIUM_SERVICE_USER')) AS t(name);

PRINT '=== procs with CHAR/RANK/PREMIUM in the name ===';
SELECT name INTO #tmp FROM sys.objects
WHERE type = 'P' AND (name LIKE '%PREMIUM%' OR name LIKE '%RANK%' OR name LIKE '%CHAR%');
SELECT name FROM #tmp ORDER BY name;
