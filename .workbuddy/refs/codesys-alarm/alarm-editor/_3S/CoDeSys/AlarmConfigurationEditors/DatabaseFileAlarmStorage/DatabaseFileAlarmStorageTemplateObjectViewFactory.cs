using System;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Views;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage;

[TypeGuid("{EE7354EF-1496-4F50-A8C2-C76C519CAE89}")]
internal sealed class DatabaseFileAlarmStorageTemplateObjectViewFactory : IModelessEditorViewFactory, IEditorViewFactory
{
	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.DatabaseFileAlarmStorageTemplateObjectEditor_Description;

	public string Name => Strings.DatabaseFileAlarmStorageTemplateObject_Name;

	public Icon SmallIcon => Utils.GetIcon("AlarmStorageTemplateSmall");

	public IEditorView Create()
	{
		return (IEditorView)(object)new DatabaseFileAlarmStorageTemplateObjectEditorView();
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		return typeof(IDatabaseFileAlarmStorageTemplateObject).IsAssignableFrom(objectType);
	}
}
