using System;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Views;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

[TypeGuid("{A6E13154-5D75-4260-B649-C6CA0E67203D}")]
internal sealed class AlarmClassObjectViewFactory : IModelessEditorViewFactory, IEditorViewFactory
{
	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.AlarmClassObjectEditor_Description;

	public string Name => Strings.AlarmClassObject_Name;

	public Icon SmallIcon => Utils.GetIcon("AlarmClassSmall");

	public IEditorView Create()
	{
		return (IEditorView)(object)new AlarmClassObjectEditorView();
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IAlarmClassObject).IsAssignableFrom(objectType))
		{
			return !typeof(IAlarmClassTemplateObject).IsAssignableFrom(objectType);
		}
		return false;
	}
}
