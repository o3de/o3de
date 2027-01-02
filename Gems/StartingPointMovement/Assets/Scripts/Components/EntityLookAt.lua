-- 
-- 
-- Copyright (c) Contributors to the Open 3D Engine Project.
-- For complete copyright and license terms please see the LICENSE at the root of this distribution.
--
-- SPDX-License-Identifier: Apache-2.0 OR MIT
--
-- 

local EntityLookAt = 
{
    Properties = 
    {
        EntityTargetToFace = {default=EntityId()},
        Advanced = {default="Edit this script to face a different axis towards the target"},
    },
    Handlers =
    {
        MyTransform = {},
        TargetTransform = {},
    }
}

function EntityLookAt:CacheTransforms()
    local myTM = TransformBus.Event.GetWorldTM(self.entityId)
    if myTM == nil then
        return false
    end

    local targetPos = TransformBus.Event.GetWorldTranslation(self.Properties.EntityTargetToFace)
    if targetPos == nil then
        return false
    end

    self.myPos = myTM:GetTranslation()
    self.targetPos = targetPos
    self.myScale = myTM:GetUniformScale()
    return self.myPos ~= nil and self.myScale ~= nil
end

function EntityLookAt:OnActivate()
    if self.Properties.EntityTargetToFace:IsValid() then
        --attach handlers
        self.myTransform = TransformNotificationBus.Connect(self.Handlers.MyTransform, self.entityId)
        self.targetTransform = TransformNotificationBus.Connect(self.Handlers.TargetTransform, self.Properties.EntityTargetToFace)
        self.Handlers.MyTransform.parent = self
        self.Handlers.TargetTransform.parent = self
        self.readyForRotation = true
        if self:CacheTransforms() then
            self:UpdateFacing()
        else
            -- Target or self transform may not be ready on the first activation frame.
            self.tickHandler = TickBus.Connect(self)
        end
    end
end

function EntityLookAt:OnTick(deltaTime, timePoint)
    if self:CacheTransforms() then
        self:UpdateFacing()
        if self.tickHandler then
            self.tickHandler:Disconnect()
            self.tickHandler = nil
        end
    end
end

function EntityLookAt.Handlers.TargetTransform:OnTransformChanged(localTM, worldTM)
    if self.parent.targetPos == nil then
        return
    end
    local distance = self.parent.targetPos - worldTM:GetTranslation()
    -- if our target has moved, Update our facing
    if not distance:IsZero(0.0001) then
        self.parent.targetPos = worldTM:GetTranslation()
        self.parent:UpdateFacing()
    end
end

function EntityLookAt.Handlers.MyTransform:OnTransformChanged(localTM, worldTM)
    -- cache the scale
    self.parent.myScale = worldTM:GetUniformScale()

    if self.parent.myPos == nil then
        return
    end
    local distance = self.parent.myPos - worldTM:GetTranslation()
    -- if we've moved then update our facing
    if self.parent.readyForRotation then
        self.parent.myPos = worldTM:GetTranslation()
        self.parent:UpdateFacing()
    end
end

function EntityLookAt:UpdateFacing()
    if self.myPos == nil or self.targetPos == nil or self.myScale == nil then
        return
    end
    self.readyForRotation = false
    -- you can use Model Space relative AxisType's of 
    -- YPositive : face directly at targetPos, 
    -- YNegative : face directly away from targetPos, 
    -- XPositive : "right shoulder" faces targetPos, 
    -- XNegative : "left shoulder" faces targetPos, 
    -- ZPositive : top faces targetPos
    -- ZNegative : bottom faces targetPos
    self.axisToFaceAtTarget = AxisType.YPositive
    local tm = MathUtils.CreateLookAt(self.myPos, self.targetPos, self.axisToFaceAtTarget)
    tm:MultiplyByUniformScale(self.myScale)
    TransformBus.Event.SetWorldTM(self.entityId, tm)    
    self.readyForRotation = true
end

function EntityLookAt:OnDeactivate()
    self.Handlers.MyTransform = {}
    self.Handlers.TargetTransform = {}
    self.myTransform = nil
    self.targetTransform = nil
    if self.tickHandler then
        self.tickHandler:Disconnect()
        self.tickHandler = nil
    end
end

return EntityLookAt
