using System;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.Messages;

internal sealed class AlarmExportMessage : IMessage
{
	private string _stMessage;

	private Severity _eSeverity;

	public int ProjectHandle => -1;

	public Guid ObjectGuid => Guid.Empty;

	public long Position => 0L;

	public short PositionOffset => 0;

	public short Length => 0;

	public string Text => _stMessage;

	public Severity Severity => _eSeverity;

	internal AlarmExportMessage(string stMessage, Severity eSeverity)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		_stMessage = stMessage;
		_eSeverity = eSeverity;
	}
}
