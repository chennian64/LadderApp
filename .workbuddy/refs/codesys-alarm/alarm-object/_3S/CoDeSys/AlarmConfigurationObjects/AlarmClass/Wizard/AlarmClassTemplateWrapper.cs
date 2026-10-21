namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.Wizard;

public sealed class AlarmClassTemplateWrapper
{
	private IAlarmClassTemplateObject _object;

	private string _stQualifiedName;

	internal IAlarmClassTemplateObject Object => _object;

	internal string QualifiedName => _stQualifiedName;

	internal AlarmClassTemplateWrapper(IAlarmClassTemplateObject obj, string stQualifiedName)
	{
		_object = obj;
		_stQualifiedName = stQualifiedName;
	}
}
