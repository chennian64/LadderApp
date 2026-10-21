namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;

public interface ITextListRowAdapter
{
	TextListRowState State { get; }

	string ID { get; set; }

	string Default { get; set; }
}
