using System;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{084BAECE-21FE-49A8-B3EF-0F8690B15764}")]
public class DeepDuplicationModeHiddenObjectAdorner : IHiddenObjectAdorner
{
	public bool ShouldBeHidden(IObject obj)
	{
		return false;
	}

	public bool ShouldBeHidden(IMetaObjectStub mos)
	{
		if (typeof(IActionObject).IsAssignableFrom(mos.ObjectType))
		{
			IObjectProperty property = mos.GetProperty(Common.GUID_ACTION_DUPLICATION_MODE_PROPERTY);
			IActionObjectDuplicationModeProperty val = (IActionObjectDuplicationModeProperty)(object)((property is IActionObjectDuplicationModeProperty) ? property : null);
			if (val != null && val.Deep && !OptionsHelper.ShowEmbeddedObjects)
			{
				return true;
			}
		}
		else if (typeof(ITransitionObject).IsAssignableFrom(mos.ObjectType))
		{
			IObjectProperty property2 = mos.GetProperty(Common.GUID_TRANSITION_DUPLICATION_MODE_PROPERTY);
			ITransitionObjectDuplicationModeProperty val2 = (ITransitionObjectDuplicationModeProperty)(object)((property2 is ITransitionObjectDuplicationModeProperty) ? property2 : null);
			if (val2 != null && val2.Deep && !OptionsHelper.ShowEmbeddedObjects)
			{
				return true;
			}
		}
		return false;
	}

	public bool ShouldBeHidden(int projectHandle, Guid objectGuid)
	{
		IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, objectGuid);
		return ShouldBeHidden(metaObjectStub);
	}
}
