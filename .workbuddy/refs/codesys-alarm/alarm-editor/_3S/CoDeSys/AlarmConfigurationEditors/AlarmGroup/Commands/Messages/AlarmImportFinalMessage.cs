using System;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.Messages;

internal sealed class AlarmImportFinalMessage : IMessage
{
	private bool _bWarningFound;

	private bool _bErrorFound;

	public int ProjectHandle => -1;

	public Guid ObjectGuid => Guid.Empty;

	public long Position => 0L;

	public short PositionOffset => 0;

	public short Length => 0;

	public string Text
	{
		get
		{
			if (_bErrorFound)
			{
				return Strings.ImportCompletedSuccessfully_Error;
			}
			if (_bWarningFound)
			{
				return Strings.ImportCompletedSuccessfully_Warning;
			}
			return Strings.ImportCompletedSuccessfully_Text;
		}
	}

	public Severity Severity => (Severity)8;

	internal AlarmImportFinalMessage(bool bWarningFound, bool bErrorFound)
	{
		_bWarningFound = bWarningFound;
		_bErrorFound = bErrorFound;
	}
}
