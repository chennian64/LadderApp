#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.MethodEditor;
using _3S.CoDeSys.MethodObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{169E90A5-A0D5-46d0-8609-B14D10081918}")]
public class NWLMethodEditorFactory : IHasDynamicIcons, IModelessEditorViewFactory, IEditorViewFactory
{
	private static readonly INWLImplementationObjectProvider NWL_IMPLEMENTATION_OBJECT_PROVIDER = (INWLImplementationObjectProvider)(object)new NWLMethodImplementationObjectProvider();

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.NWLMethodEditorFactory_Description;

	public string Name => Strings.NWLMethodEditorFactory_Name;

	public Icon SmallIcon => Icons.NWLMethodSmall;

	public IEditorView Create()
	{
		IMethodEditor val = APEnvironment.CreateMethodEditor();
		Debug.Assert(val != null);
		NWLEditor nWLEditor = new NWLEditor();
		nWLEditor.Initialize((IEditor)(object)val, NWL_IMPLEMENTATION_OBJECT_PROVIDER);
		val.Initialize((IEditorView)(object)nWLEditor);
		return (IEditorView)(object)val;
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IPOUMethodObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 2 && typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]))
		{
			return typeof(INWLImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]);
		}
		return false;
	}

	public Icon GetSmallIcon(IMetaObjectStub mos)
	{
		if (((IObjectManager2)APEnvironment.ObjectMgr).IsObjectLoaded(mos.ProjectHandle, mos.ObjectGuid))
		{
			IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(mos.ProjectHandle, mos.ObjectGuid);
			if (objectToRead != null)
			{
				IObject @object = objectToRead.Object;
				IPOUMethodObject val = (IPOUMethodObject)(object)((@object is IPOUMethodObject) ? @object : null);
				if (val != null)
				{
					IImplementationObject implementation = val.Implementation;
					string defaultViewMode = ((INWLImplementationObject)((implementation is INWLImplementationObject) ? implementation : null)).DefaultViewMode;
					if (defaultViewMode == "Ld")
					{
						return Icons.LDMethodSmall;
					}
					if (defaultViewMode == "Il")
					{
						return Icons.ILMethodSmall;
					}
				}
			}
		}
		return Icons.NWLMethodSmall;
	}

	public Icon GetLargeIcon(IMetaObjectStub mos)
	{
		return SmallIcon;
	}
}
