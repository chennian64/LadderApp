using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ImplementationObject;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{13C55F2E-A820-4B3A-8A86-F42BD395D87F}")]
public class PageOrientedCFCImplementationObjectFactory : IImplementationObjectFactory2, IImplementationObjectFactory
{
	public string Name => Strings.PageOrientedFactoryName;

	public string Description => Name;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCObject.Resources.CFCSmall.ico");

	public Icon LargeIcon => SmallIcon;

	public bool IsAvailable
	{
		get
		{
			if (APEnvironment.Engine.OEMCustomization.HasValue("CFCObject", "ImplementationDisabledCFCPageoriented") && APEnvironment.Engine.OEMCustomization.GetBoolValue("CFCObject", "ImplementationDisabledCFCPageoriented"))
			{
				return false;
			}
			return true;
		}
	}

	public IImplementationObject Create()
	{
		CFCPage cFCPage = new CFCPage();
		PageOrientedCFCImplementationObject pageOrientedCFCImplementationObject = new PageOrientedCFCImplementationObject();
		pageOrientedCFCImplementationObject.Items.Add((ICFCItem)(object)cFCPage);
		return (IImplementationObject)(object)pageOrientedCFCImplementationObject;
	}
}
