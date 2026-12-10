-- Global menu snow effect. The Director owns this node as its notification node,
-- so it survives scene/layer replacements without restarting the particles.
SnowSystem = SnowSystem or {}

function SnowSystem.startSnow()
    local director = CCDirector:sharedDirector()

    -- Keep an existing effect when changing menu scenes; never duplicate it.
    if director:getNotificationNode() then
        return
    end

    local snowRoot = CCNode:create()
    local snow = CCParticleSnow:create()
    if not snowRoot or not snow then
        return
    end

    -- Slightly smaller particles; built-in falling speed and motion are unchanged.
    snow:setScale(0.65)
    snowRoot:addChild(snow)

    -- Rendered independently from the active scene, so transitions do not restart it.
    director:setNotificationNode(snowRoot)
end

return SnowSystem
