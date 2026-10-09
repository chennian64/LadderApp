namespace Inovance.InoPro.InoControls;

public interface ITreeTableViewEventListener
{
	void OnBeginEdit(object sender);

	void OnEndEdit(object sender);

	bool ShallOpenToolTip();
}
