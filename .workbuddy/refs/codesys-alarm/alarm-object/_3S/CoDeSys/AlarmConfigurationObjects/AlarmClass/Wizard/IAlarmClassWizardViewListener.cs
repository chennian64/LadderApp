namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.Wizard;

internal interface IAlarmClassWizardViewListener
{
	IAlarmClassTemplateObject AlarmClassTemplate { get; }

	void Initialize();

	void TemplateChanged(IAlarmClassTemplateObject alarmClassTemplateObject);
}
