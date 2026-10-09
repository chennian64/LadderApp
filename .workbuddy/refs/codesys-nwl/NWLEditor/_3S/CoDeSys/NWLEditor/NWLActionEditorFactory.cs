#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{B6695AB5-1993-43be-B76A-08080C9934AE}")]
public class NWLActionEditorFactory : IHasDynamicIcons, IModelessEditorViewFactory, IEditorViewFactory
{
	private static readonly INWLImplementationObjectProvider NWL_IMPLEMENTATION_OBJECT_PROVIDER = (INWLImplementationObjectProvider)(object)new NWLActionImplementationObjectProvider();

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.NWLActionEditorFactory_Description;

	public string Name => Strings.NWLActionEditorFactory_Name;

	public Icon SmallIcon => Icons.NWLActionSmall;

	public IEditorView Create()
	{
		IActionEditor val = APEnvironment.CreateActionEditor();
		Debug.Assert(val != null);
		NWLEditor nWLEditor = new NWLEditor();
		nWLEditor.Initialize((IEditor)(object)val, NWL_IMPLEMENTATION_OBJECT_PROVIDER);
		val.Initialize((IEditorView)(object)nWLEditor);
		return (IEditorView)(object)val;
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IActionObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 1)
		{
			return typeof(INWLImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]);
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
				IActionObject val = (IActionObject)(object)((@object is IActionObject) ? @object : null);
				if (val != null)
				{
					IImplementationObject implementation = val.Implementation;
					string defaultViewMode = ((INWLImplementationObject)((implementation is INWLImplementationObject) ? implementation : null)).DefaultViewMode;
					if (defaultViewMode == "Ld")
					{
						return Icons.LDActionSmall;
					}
					if (defaultViewMode == "Il")
					{
						return Icons.ILActionSmall;
					}
				}
			}
		}
		return Icons.NWLActionSmall;
	}

	public Icon GetLargeIcon(IMetaObjectStub mos)
	{
		return SmallIcon;
	}
}
