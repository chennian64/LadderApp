using System;
using System.Drawing;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.NWLEditor;

public class NWLFactoryBase : IHasDynamicIcons
{
	public Icon SmallIcon => null;

	public Icon LargeIcon => SmallIcon;

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IPOUObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 2 && typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]))
		{
			return typeof(INWLImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]);
		}
		return false;
	}

	public Icon GetSmallIcon(IMetaObjectStub mos)
	{
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Invalid comparison between Unknown and I4
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Invalid comparison between Unknown and I4
		if (((IObjectManager2)APEnvironment.ObjectMgr).IsObjectLoaded(mos.ProjectHandle, mos.ObjectGuid))
		{
			IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(mos.ProjectHandle, mos.ObjectGuid);
			if (objectToRead != null)
			{
				IObject @object = objectToRead.Object;
				IPOUObject val = (IPOUObject)(object)((@object is IPOUObject) ? @object : null);
				if (val != null)
				{
					if ((int)val.Level == 1)
					{
						return Icons.NWLSafetyBasicSmall;
					}
					if ((int)val.Level == 2)
					{
						return Icons.NWLSafetyExtendedSmall;
					}
					IImplementationObject implementation = val.Implementation;
					string defaultViewMode = ((INWLImplementationObject)((implementation is INWLImplementationObject) ? implementation : null)).DefaultViewMode;
					if (defaultViewMode == "Ld")
					{
						return Icons.LDSmall;
					}
					if (defaultViewMode == "Il")
					{
						return Icons.ILSmall;
					}
				}
			}
		}
		return Icons.NWLSmall;
	}

	public Icon GetLargeIcon(IMetaObjectStub mos)
	{
		return SmallIcon;
	}
}
