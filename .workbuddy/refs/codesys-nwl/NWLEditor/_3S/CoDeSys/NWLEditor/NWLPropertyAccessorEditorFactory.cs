#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.PropertyEditor;
using _3S.CoDeSys.PropertyObject;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{fde6d0f2-5950-4577-97cd-74b2a6d77a42}")]
public class NWLPropertyAccessorEditorFactory : IHasDynamicIcons, IModelessEditorViewFactory, IEditorViewFactory
{
	private static readonly INWLImplementationObjectProvider NWL_IMPLEMENTATION_OBJECT_PROVIDER = (INWLImplementationObjectProvider)(object)new NWLAccessorImplementationObjectProvider();

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.NWLPropertyEditorFactory_Description;

	public string Name => Strings.NWLPropertyEditorFactory_Name;

	public Icon SmallIcon => Icons.NWLPropertySmall;

	public static Guid TypeGuid => ((TypeGuidAttribute)typeof(NWLPropertyAccessorEditorFactory).GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;

	public IEditorView Create()
	{
		IPropertyAccessorEditor val = APEnvironment.CreatePropertyAccessorEditor();
		Debug.Assert(val != null);
		NWLEditor nWLEditor = new NWLEditor();
		nWLEditor.Initialize((IEditor)(object)val, NWL_IMPLEMENTATION_OBJECT_PROVIDER);
		val.Initialize((IEditorView)(object)nWLEditor);
		return (IEditorView)(object)val;
	}

	public bool AcceptsObjectType(Type objectItfType, Type[] embeddedObjectItfTypes)
	{
		if (typeof(IPropertyAccessorObject).IsAssignableFrom(objectItfType) && embeddedObjectItfTypes != null && embeddedObjectItfTypes.Length == 2 && typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectItfTypes[0]))
		{
			return typeof(INWLImplementationObject).IsAssignableFrom(embeddedObjectItfTypes[1]);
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
				IPropertyAccessorObject val = (IPropertyAccessorObject)(object)((@object is IPropertyAccessorObject) ? @object : null);
				if (val != null)
				{
					IImplementationObject implementation = val.Implementation;
					string defaultViewMode = ((INWLImplementationObject)((implementation is INWLImplementationObject) ? implementation : null)).DefaultViewMode;
					if (defaultViewMode == "Ld")
					{
						return Icons.LDPropertySmall;
					}
					if (defaultViewMode == "Il")
					{
						return Icons.ILPropertySmall;
					}
				}
			}
		}
		return Icons.NWLPropertySmall;
	}

	public Icon GetLargeIcon(IMetaObjectStub mos)
	{
		return SmallIcon;
	}
}
