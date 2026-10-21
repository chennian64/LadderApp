using System.Collections.Generic;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.Wizard;

internal interface IAlarmClassWizardModelListener
{
	void SetAlarmClassTemplateInstances(ICollection<AlarmClassTemplateWrapper> templates);
}
