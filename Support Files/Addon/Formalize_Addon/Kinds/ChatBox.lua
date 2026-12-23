-- Formalize: layer kinds "chat" and "chatinput".
local S = Formalize
local W = S.Widgets
local Vector = W.Vector

---------------------------------------------------------------------------
-- chat / chatinput: Formalize's own chat lives in Chat.lua (S.Chat); here only the layer's picture.
---------------------------------------------------------------------------
function W.BuildChat(lf, layout, l, preview)
    Vector(lf, layout, l)
    if S.Chat and S.Chat.Build then S.Chat.Build(lf, layout, l, preview) end
end

function W.BuildChatInput(lf, layout, l)
    Vector(lf, layout, l)
    lf.FormalizeChatInputBox = true
    if S.Chat and S.Chat.BuildInput then S.Chat.BuildInput(lf, layout, l) end
end
