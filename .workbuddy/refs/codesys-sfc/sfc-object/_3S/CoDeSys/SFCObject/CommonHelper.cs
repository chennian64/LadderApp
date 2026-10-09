using System;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{CDF40BA5-FDD6-40E2-A716-BFAFE13599CE}")]
public class CommonHelper : ICommonHelper
{
	public IMetaObjectStub GetActionSubObject(int nProjectHandle, Guid objGuid, ISFCAttribute sfcActionAttribute)
	{
		return Common.GetActionSubObject(nProjectHandle, objGuid, sfcActionAttribute);
	}

	public IMetaObjectStub GetPOUObject(ISFCImplementationObject impl)
	{
		return Common.GetPOUObject(impl);
	}

	public IMetaObjectStub GetPOUObject(int nProjectHandle, Guid objGuid)
	{
		return Common.GetPOUObject(nProjectHandle, objGuid);
	}

	public IMetaObjectStub GetSubObjectOfPOU(IMetaObjectStub mosPOU, string stChild)
	{
		return Common.GetSubObjectOfPOU(mosPOU, stChild);
	}

	public IMetaObjectStub GetTransitionSubObject(int nProjectHandle, Guid objGuid, ISFCAttribute sfcTransitionNameAttribute)
	{
		return Common.GetTransitionSubObject(nProjectHandle, objGuid, sfcTransitionNameAttribute);
	}

	public bool IsActionObjectEmbedded(IMetaObjectStub mosAction)
	{
		return Common.IsActionObjectEmbedded(mosAction);
	}

	public bool IsTransitionObjectEmbedded(IMetaObjectStub mosTransition)
	{
		return Common.IsTransitionObjectEmbedded(mosTransition);
	}

	public ISFCObjectReference[] FindActionAndTransitionReferences(int nProjectHandle, Guid objGuid, ObjectsCollectorModes collectorMode)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		return Common.FindActionAndTransitionReferences(nProjectHandle, objGuid, collectorMode).ToArray();
	}

	public TransitionMonitoringType TransitionMonitoringType(IMetaObjectStub mosTransition)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		return Common.TransitionMonitoringType(mosTransition);
	}
}
