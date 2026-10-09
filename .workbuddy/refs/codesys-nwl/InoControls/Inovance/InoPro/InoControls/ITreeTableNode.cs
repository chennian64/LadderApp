namespace Inovance.InoPro.InoControls;

public interface ITreeTableNode
{
	int ChildCount { get; }

	bool HasChildren { get; }

	ITreeTableNode Parent { get; }

	ITreeTableNode GetChild(int nIndex);

	int GetIndex(ITreeTableNode node);

	object GetValue(int nColumnIndex);

	bool IsEditable(int nColumnIndex);

	void SetValue(int nColumnIndex, object value);

	void SwapChildren(int nIndex1, int nIndex2);
}
