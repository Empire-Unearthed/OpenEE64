-- NeoEE v2.0.0.5: what it changes in the game's tables.
-- Made by phase4/neoee_convert.py from EmpireEarthGold's table diffs,
-- written in syntax B by phase4/aocmod/syntaxb/convert_a_to_b.py.

game_variant "Hyperion" {
    based_on         = "Tournament",
    index            = 3,
    morale_bonus     = -2,
    name_id          = "game_variant_hyperactive",
    work_time_factor = 0,
    -- (key +0x64: nothing reads it)
}

game_variant "DeathMatch" {
    based_on         = "Tournament",
    index            = 4,
    name_id          = "game_variant_extreme",
    work_time_factor = 0.5,
    -- (key +0x64: nothing reads it)
}

game_variant "Medium" {
    based_on         = "Standard",
    index            = 5,
    morale_bonus     = 1,
    name_id          = "game_variant_hybrid",
    work_time_factor = 1.33000004,
    -- (key +0x64: nothing reads it)
}

starting_resources "Unlimited- Resc" {
    based_on = "Standard - Low",
    food     = 16771834,
    gold     = 16771834,
    index    = 6,
    iron     = 2030037754,
    name_id  = "unlimited_resources",
    stone    = 16771834,
    wood     = 16771834,
    -- (key +0x64: nothing reads it)
}

starting_resources "NoResources  x" {
    based_on = "Tournament - Low",
    food     = 0,
    index    = 7,
    name_id  = "aiparam_none",
    stone    = 0,
    wood     = 0,
    -- (key +0x64: nothing reads it)
}

control "Chat Custom Radio Button" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (chat.customRadio.unknown100 +0x288: nothing reads it)
}

control "D Food Button 2" { control_type = 1 }
control "D Wood Button 2" { control_type = 1 }
control "D Stone Button 2" { control_type = 1 }
control "D Gold Button 2" { control_type = 1 }
control "D Iron Button 2" { control_type = 1 }
control "D Food Button 3" { control_type = 1 }
control "D Wood Button 3" { control_type = 1 }
control "D Stone Button 3" { control_type = 1 }
control "D Gold Button 3" { control_type = 1 }
control "D Iron Button 3" { control_type = 1 }
control "D Food Button 4" { control_type = 1 }
control "D Wood Button 4" { control_type = 1 }
control "D Stone Button 4" { control_type = 1 }
control "D Gold Button 4" { control_type = 1 }
control "D Iron Button 4" { control_type = 1 }
control "D Food Button 5" { control_type = 1 }
control "D Wood Button 5" { control_type = 1 }
control "D Stone Button 5" { control_type = 1 }
control "D Gold Button 5" { control_type = 1 }
control "D Iron Button 5" { control_type = 1 }
control "D Food Button 6" { control_type = 1 }
control "D Wood Button 6" { control_type = 1 }
control "D Stone Button 6" { control_type = 1 }
control "D Gold Button 6" { control_type = 1 }
control "D Iron Button 6" { control_type = 1 }
control "D Food Button 7" { control_type = 1 }
control "D Wood Button 7" { control_type = 1 }
control "D Stone Button 7" { control_type = 1 }
control "D Gold Button 7" { control_type = 1 }
control "D Iron Button 7" { control_type = 1 }
control "D Food Button 8" { control_type = 1 }
control "D Wood Button 8" { control_type = 1 }
control "D Stone Button 8" { control_type = 1 }
control "D Gold Button 8" { control_type = 1 }
control "D Iron Button 8" { control_type = 1 }
control "D Food Button 9" { control_type = 1 }
control "D Wood Button 9" { control_type = 1 }
control "D Stone Button 9" { control_type = 1 }
control "D Gold Button 9" { control_type = 1 }
control "D Iron Button 9" { control_type = 1 }
control "D Food Button 10" { control_type = 1 }
control "D Wood Button 10" { control_type = 1 }
control "D Stone Button 10" { control_type = 1 }
control "D Gold Button 10" { control_type = 1 }
control "D Iron Button 10" { control_type = 1 }
control "D Food Button 11" { control_type = 1 }
control "D Wood Button 11" { control_type = 1 }
control "D Stone Button 11" { control_type = 1 }
control "D Gold Button 11" { control_type = 1 }
control "D Iron Button 11" { control_type = 1 }
control "D Food Button 12" { control_type = 1 }
control "D Wood Button 12" { control_type = 1 }
control "D Stone Button 12" { control_type = 1 }
control "D Gold Button 12" { control_type = 1 }
control "D Iron Button 12" { control_type = 1 }
control "D Food Button 13" { control_type = 1 }
control "D Wood Button 13" { control_type = 1 }
control "D Stone Button 13" { control_type = 1 }
control "D Gold Button 13" { control_type = 1 }
control "D Iron Button 13" { control_type = 1 }
control "D Food Button 14" { control_type = 1 }
control "D Wood Button 14" { control_type = 1 }
control "D Stone Button 14" { control_type = 1 }
control "D Gold Button 14" { control_type = 1 }
control "D Iron Button 14" { control_type = 1 }
control "D Food Button 15" { control_type = 1 }
control "D Wood Button 15" { control_type = 1 }
control "D Stone Button 15" { control_type = 1 }
control "D Gold Button 15" { control_type = 1 }
control "D Iron Button 15" { control_type = 1 }
control "D Food Button 16" { control_type = 1 }
control "D Wood Button 16" { control_type = 1 }
control "D Stone Button 16" { control_type = 1 }
control "D Gold Button 16" { control_type = 1 }
control "D Iron Button 16" { control_type = 1 }

control "D Clear Tributes Button" {
    background_opacity = 0,
    bottom_offset      = 0,
    left_offset        = 0,
    right_offset       = 0,
    top_offset         = 0,
    -- (diplomacy.clearTributes.unknown100 +0x288: nothing reads it)
}

control "D Cancel Button" {
    background_opacity = 0,
    bottom_offset      = 0,
    left_offset        = 0,
    right_offset       = 0,
    top_offset         = 0,
    -- (diplomacy.cancel.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 2" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat2.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 3" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat3.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 4" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat4.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 5" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat5.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 6" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat6.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 7" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat7.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 8" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat8.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 9" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat9.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 10" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat10.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 11" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat11.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 12" {
    bottom_offset = 0,
    id            = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat12.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 13" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat13.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 14" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat14.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 15" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat15.unknown100 +0x288: nothing reads it)
}

control "D Custom Chat Checkbox 16" {
    bottom_offset = 0,
    left_offset   = 0,
    right_offset  = 0,
    top_offset    = 0,
    -- (diplomacy.customChat16.unknown100 +0x288: nothing reads it)
}

world_value "#26" {
    long_value  = 200,   -- unitLimit.min
    long_value2 = 4000,   -- unitLimit.max
}

world_value "#48" {
    long_value = 20,   -- startingCitizens.max
}

world_value "#77" {
    long_value = 30,   -- wondersForVictory.max
}
