using System;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Views;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage;

[TypeGuid("{C8783216-8168-4630-8E9F-5F652EF672D8}")]
internal sealed class DatabaseFileAlarmStorageObjectViewFactory : IModelessEditorViewFactory, IEditorViewFactory
{
	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.DatabaseFileAlarmStorageObjectEditor_Description;

	public string Name => Strings.DatabaseFileAlarmStorageObject_Name;

	public Icon SmallIcon => Utils.GetIcon("AlarmStorageFilesystemSmall");

	public IEditorView Create()
	{
		return (IEditorView)(object)new DatabaseFileAlarmStorageObjectEditorView();
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IDatabaseFileAlarmStorageObject).IsAssignableFrom(objectType))
		{
			return !typeof(IDatabaseFileAlarmStorageTemplateObject).IsAssignableFrom(objectType);
		}
		return false;
	}
}
