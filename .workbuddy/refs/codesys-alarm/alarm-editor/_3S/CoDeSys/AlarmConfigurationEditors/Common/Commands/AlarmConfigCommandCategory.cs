using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common.Commands;

[TypeGuid("{BFD25178-601A-4C58-9309-2DA9E11C70E3}")]
public sealed class AlarmConfigCommandCategory : ICommandCategory
{
	public string Description => Strings.AlarmConfigCommandCategoryDescription;

	public string Text => Strings.AlarmConfigCommandCategoryText;
}
