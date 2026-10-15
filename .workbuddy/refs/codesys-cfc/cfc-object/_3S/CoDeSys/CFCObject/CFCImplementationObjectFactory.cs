using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ImplementationObject;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{A4E3BC72-255D-4cf1-93A5-3D12DA67B2E1}")]
public class CFCImplementationObjectFactory : IImplementationObjectFactory2, IImplementationObjectFactory
{
	public Icon LargeIcon => SmallIcon;

	public string Description => Name;

	public string Name => Strings.FactoryName;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCObject.Resources.CFCSmall.ico");

	public bool IsAvailable
	{
		get
		{
			if (APEnvironment.Engine.OEMCustomization.HasValue("CFCObject", "ImplementationDisabledCFC") && APEnvironment.Engine.OEMCustomization.GetBoolValue("CFCObject", "ImplementationDisabledCFC"))
			{
				return false;
			}
			return true;
		}
	}

	public IImplementationObject Create()
	{
		return (IImplementationObject)(object)new CFCImplementationObject();
	}
}
