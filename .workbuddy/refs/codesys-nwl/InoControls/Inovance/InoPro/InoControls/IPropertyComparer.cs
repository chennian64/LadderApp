namespace Inovance.InoPro.InoControls;

public interface IPropertyComparer
{
	bool SortAscending { get; set; }

	bool SortByType { get; set; }

	int Compare(IPropertyNode node1, IPropertyNode node2);
}
