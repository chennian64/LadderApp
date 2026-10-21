using System;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Views;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

[TypeGuid("{DF8BA1F9-8D8B-4BCB-B433-8A1BA59728EF}")]
internal sealed class AlarmClassTemplateObjectViewFactory : IModelessEditorViewFactory, IEditorViewFactory
{
	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.AlarmClassTemplateObjectEditor_Description;

	public string Name => Strings.AlarmClassTemplateObject_Name;

	public Icon SmallIcon => Utils.GetIcon("AlarmClassTemplateSmall");

	public IEditorView Create()
	{
		return (IEditorView)(object)new AlarmClassTemplateObjectEditorView();
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		return typeof(IAlarmClassTemplateObject).IsAssignableFrom(objectType);
	}
}
