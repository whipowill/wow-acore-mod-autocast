-- AutoCast: per-character switches, remembered between sessions (.autocast on|off, .autofish on|off).
-- No row = the defaults: combat rotation OFF, auto fishing ON.
CREATE TABLE IF NOT EXISTS `autocast_settings` (
    `guid`   INT UNSIGNED NOT NULL COMMENT 'characters.guid',
    `combat` TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '1 = combat rotation on',
    `fish`   TINYINT UNSIGNED NOT NULL DEFAULT 1 COMMENT '1 = auto fishing on',
    PRIMARY KEY (`guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
