using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;

public interface ITextListAdapter
{
	string Name { get; }

	string TechnicalName { get; }

	bool Available { get; }

	ITextListObject TextListObject { get; }

	bool ContainsId(string stID);

	bool AddId(string stID);

	bool RemoveId(string stID);

	bool RenameId(string stOldID, string stNewID);

	void SetText(string stID, string stText);

	ITextListRowAdapter GetText(string stID);
}
