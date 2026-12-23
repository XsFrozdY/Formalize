-- Formalize: the shared scan policy's rules for custom code (upload_policy.json, written by
-- the Designer when it installs the addon). The sandbox blocks these on top of its own list,
-- so the addon, the Designer and the store gate judge code the same way.
Formalize.Policy = {
    version = "p1-4af49ac7d71d0b12",
    denied_names = {
        "BNSendGameData", "BNSendWhisper", "C_ChatInfo", "ChatThrottleLib", "CreateMacro", "EditMacro",
        "GuildRoster", "InviteUnit", "RunScript", "SendAddonMessage", "SendChatMessage", "SetBinding",
        "SetBindingClick", "SetOverrideBinding", "SetOverrideBindingClick", "_G", "collectgarbage", "coroutine",
        "debug", "dofile", "gcinfo", "getfenv", "getmetatable", "hooksecurefunc",
        "io", "issecure", "load", "loadfile", "loadstring", "module",
        "newproxy", "os", "package", "rawequal", "rawget", "rawlen",
        "rawset", "require", "securecall", "setfenv",
    },
    denied_fields = {
        "Click", "EnableKeyboard", "ExecuteAttribute", "GetAttribute", "GetChildren", "GetNumChildren",
        "GetNumRegions", "GetParent", "GetRegions", "GetScript", "RunScript", "SetAttribute",
        "SetBinding", "SetPropagateKeyboardInput", "SetToplevel", "SetUserPlaced", "dump", "loadstring",
    },
    denied_field_substrings = {
        "Attribute", "Secure",
    },
    denied_text = {
        "..\\", ".dll", ".exe", "://", "\\\\", "c:\\",
        "file:", "javascript:", "www.",
    },
    denied_string_escapes = "HhTtKkAa",
}
