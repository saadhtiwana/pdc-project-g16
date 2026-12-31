# Jenkins with its plugins and its settings inside, so a new one is ready after one command.
FROM jenkins/jenkins:lts-jdk21
USER root
RUN apt-get update && apt-get install -y --no-install-recommends docker-cli && rm -rf /var/lib/apt/lists/*
RUN jenkins-plugin-cli --plugins workflow-aggregator git github job-dsl configuration-as-code pipeline-graph-view
COPY jenkins.yaml /usr/share/jenkins/ref/jenkins.yaml
ENV CASC_JENKINS_CONFIG=/var/jenkins_home/jenkins.yaml JAVA_OPTS="-Djenkins.install.runSetupWizard=false -Xmx768m"
