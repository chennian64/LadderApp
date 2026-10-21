using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal interface IClipboardData : IArchivable
{
	string Format { get; }
}
