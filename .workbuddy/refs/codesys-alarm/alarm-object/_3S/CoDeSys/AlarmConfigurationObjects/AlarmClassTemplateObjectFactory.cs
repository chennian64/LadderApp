using System;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{BC64F040-8EF0-4ECF-87C3-C136B2A2F637}")]
internal sealed class AlarmClassTemplateObjectFactory : AlarmConfigurationTemplateObjectFactory, IObjectFactory
{
	public Guid Namespace => Guids.ALARM_CLASS_TEMPLATE_NAMESPACE;

	public string Name => Strings.AlarmClassTemplateObjectName;

	public string Description => Strings.AlarmClassTemplateObjectDescription;

	public override Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmClassTemplateSmall.ico");

	public string ObjectBaseName => "AlarmClassTemplate";

	public Type ObjectType => typeof(AlarmClassTemplateObject);

	public override IObject Create()
	{
		return (IObject)(object)new AlarmClassTemplateObject();
	}

	public override bool AcceptsParentObject(IObject parentObject)
	{
		return parentObject == null;
	}
}
