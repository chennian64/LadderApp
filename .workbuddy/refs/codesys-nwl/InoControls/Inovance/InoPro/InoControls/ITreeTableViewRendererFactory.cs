using System;

namespace Inovance.InoPro.InoControls;

public interface ITreeTableViewRendererFactory
{
	ITreeTableViewRenderer CreateTreeTableViewRenderer(Guid guid);
}
