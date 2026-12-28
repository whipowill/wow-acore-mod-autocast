-- AutoCast: per-character druid switches that are remembered between sessions (.autocast autoshift / bear / bearweave / snareshift [on|off|default]).
-- One row per switch the character changed; no row = the server config value (AutoCast.Druid.AutoShift / PreferBear / Bearweave / SnareShift).
-- flag: 0 = CF_DRUID_AUTOSHIFT, 1 = CF_DRUID_PREFER_BEAR, 2 = CF_DRUID_BEARWEAVE, 3 = CF_DRUID_PREDATORY_HEAL, 6 = CF_DRUID_SNARESHIFT, 7 = CF_AUTOLOOT, 8 = CF_AUTOLOOT_GREY, 9 = CF_AUTOLOOT_TRADE, 10 = CF_AUTOLOOT_ALL, 11 = CF_PET (the numbers of enum CfgFlag in src/Engine.h)   val: 0 = off, 1 = on
CREATE TABLE IF NOT EXISTS `autocast_flags` (
    `guid` INT UNSIGNED NOT NULL COMMENT 'characters.guid',
    `flag` TINYINT UNSIGNED NOT NULL,
    `val`  TINYINT UNSIGNED NOT NULL,
    PRIMARY KEY (`guid`, `flag`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
