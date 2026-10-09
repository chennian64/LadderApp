using System;

namespace Inovance.InoPro.InoControls;

public interface ITreeTableViewEditorFactory
{
	ITreeTableViewEditor CreateTreeTableViewEditor(Guid guid);
}
