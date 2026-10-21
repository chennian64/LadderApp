using System;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Views;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;

[TypeGuid("{58585B75-F2B6-4350-BDB4-8AEE170633A0}")]
internal sealed class AlarmGroupObjectViewFactory : IModelessEditorViewFactory, IEditorViewFactory
{
	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.AlarmGroupObjectEditor_Description;

	public string Name => Strings.AlarmGroupObject_Name;

	public Icon SmallIcon => Utils.GetIcon("AlarmGroupSmall");

	public IEditorView Create()
	{
		return (IEditorView)(object)new AlarmGroupObjectEditorView();
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		return typeof(IAlarmGroupObject).IsAssignableFrom(objectType);
	}
}
