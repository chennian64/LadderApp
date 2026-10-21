using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{928B4C89-EF73-4200-A9A5-3C2743CEB8B1}")]
[StorageVersion("3.4.3.0")]
internal sealed class NoLimit : GenericObject2, IFileLimit
{
	public FileLimit Type => (FileLimit)0;
}
